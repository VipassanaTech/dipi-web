<?php
// Login code for new devices (owner, 23 Dec 2026): a person who logs in on
// the website from a computer or phone DIPI does not know gets a 6-digit code by email and must type it before DIPI
// opens. A confirmed device is remembered for 30 days. Server accounts (API roles) skip it, but only when they log in
// from their own server's address. Password-reset links get the code too, so a reset link alone never opens DIPI.
// Addresses below are documentation examples (198.51.100.x = a server, 203.0.113.x = anyone else).
// Made-up accounts in a rolled-back transaction; email goes to Drupal's test mail collector, nothing is sent.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-login-code.php
require __DIR__ . '/lib.php';

global $conf, $user;
$conf['mail_system'] = array('default-system' => 'TestingMailSystem');   // capture, never send
$GLOBALS['lc_saved_user'] = $user;

function lc_mails() { $m = variable_get('drupal_test_email_collector', array()); return is_array($m) ? $m : array(); }
function lc_last_mail() { $m = lc_mails(); return $m ? end($m) : array('to' => '', 'subject' => '', 'body' => ''); }
function lc_clear_mails() { variable_set('drupal_test_email_collector', array()); }
function lc_ip($ip) { $x = &drupal_static('ip_address'); $x = $ip; }   // the address ip_address() gives
function lc_code($m) { return preg_match('/code is:\s*(\d{6})\b/', $m['body'], $x) ? $x[1] : ''; }
// Straight into the table: user_save() would run DIPI's user-change log, which needs an existing account number.
function lc_make_user($mail, $role = '') {
  $uid = db_next_id(db_query('SELECT MAX(uid) FROM {users}')->fetchField());
  db_insert('users')->fields(array('uid' => $uid, 'name' => 'zzq-lc-' . $uid, 'pass' => 'not-a-real-hash', 'mail' => $mail,
    'init' => $mail, 'status' => 1, 'created' => REQUEST_TIME))->execute();
  if ($role !== '' && ($r = user_role_load_by_name($role)))
    db_insert('users_roles')->fields(array('uid' => $uid, 'rid' => $r->rid))->execute();
  return user_load($uid, TRUE);
}

t_in_txn(function () {
  global $conf, $user;
  $conf['dh_login_code_enabled'] = 1;
  $conf['dh_login_code_exempt_ips'] = array('198.51.100.7');
  $_SESSION = array();
  $_COOKIE = array();
  lc_clear_mails();

  echo "Which door a login came through\n";
  t_eq(dh_login_code_channel(''), 'web', 'front page login = website');
  t_eq(dh_login_code_channel('user/login'), 'web', 'login page = website');
  t_eq(dh_login_code_channel('centre/7'), 'web', 'login box on another page = website');
  t_eq(dh_login_code_channel('user/reset/5/1797290570/abc/login'), 'reset', 'emailed password-reset link');
  t_eq(dh_login_code_channel('dcv/login'), 'app', 'Dipi App');
  t_eq(dh_login_code_channel('api/user/login.json'), 'app', 'API login');
  t_eq(dh_login_code_channel('mitra/user/login'), 'app', 'Mitra login');
  t_eq(dh_login_code_channel('zeroday/user/login'), 'app', 'Zero Day phone app (its own API address)');
  t_eq(dh_login_code_channel('apix/user/login'), 'web', 'an address that only starts like one is not an app door');

  $a = lc_make_user('zzq-lc-person@example.com');
  $user = $a;

  echo "\nSwitched off: nothing changes\n";
  $conf['dh_login_code_enabled'] = 0;
  t_eq(dh_login_code_on_login($a, 'user/login'), 'off', 'login goes through as today');
  t_ok(empty($_SESSION['dh_login_code']) && !lc_mails(), 'no code asked, no email');
  $conf['dh_login_code_enabled'] = 1;

  echo "\nServer accounts skip the code, but only from their own server\n";
  $srv = lc_make_user('zzq-lc-server@example.com', 'API Schedule');
  lc_ip('198.51.100.7');
  t_eq(dh_login_code_on_login($srv, 'api/user/login.json'), 'exempt', 'schedule-site account from its own server');
  t_eq(dh_login_code_on_login($srv, 'user/login'), 'exempt', 'also on a website address (the schedule site calls autofill)');
  t_ok(empty($_SESSION['dh_login_code']) && !lc_mails(), 'no code asked, no email');
  lc_ip('203.0.113.5');
  $user = $srv;
  t_eq(dh_login_code_on_login($srv, 'user/login'), 'sent', 'the same account from any other address gets a code (its password may be stolen)');
  $_SESSION = array();
  t_eq(dh_login_code_on_login($srv, 'api/user/login.json'), 'app-open', 'and through an app door from another address ...');
  t_eq(dh_login_code_gate_action('centre/7'), 'app-only', '... it cannot open website pages');
  $_SESSION = array();
  lc_clear_mails();
  lc_ip('127.0.0.1');
  $user = $a;

  echo "\nApps: no code in this first step, but an app login cannot open website pages\n";
  t_eq(dh_login_code_on_login($a, 'dcv/login'), 'app-open', 'Dipi App login: no code asked');
  t_ok(empty($_SESSION['dh_login_code']), 'not waiting for a code');
  t_eq(dh_login_code_gate_action('dcv/courses'), 'allow', 'the app works as today');
  t_eq(dh_login_code_gate_action('api/dipi/anything'), 'allow', 'API calls work as today');
  t_eq(dh_login_code_gate_action('centre/7'), 'app-only', 'the same login is refused on website pages (no way round the code)');
  t_eq(dh_login_code_gate_action(''), 'app-only', 'also the front page');
  t_eq(dh_login_code_gate_action('user/logout'), 'allow', 'log out works');
  $_SESSION = array();
  lc_ip('198.51.100.7');
  $user = $srv;
  dh_login_code_on_login($srv, 'api/user/login.json');
  t_eq(dh_login_code_gate_action('autofill/fetch'), 'allow', 'server accounts from their own server are not limited');
  lc_ip('127.0.0.1');
  $user = $a;
  $_SESSION = array();
  dh_login_code_on_login($a, 'api/user/login.json');
  dh_login_code_on_login($a, 'user/login');
  t_eq(dh_login_code_gate_action('centre/7'), 'page', 'a later website login in the same browser goes to the code page, not the app refusal');
  $_SESSION = array();
  lc_clear_mails();

  echo "\nPassword-reset links also need the code, then go on to the new-password page\n";
  t_eq(dh_login_code_on_login($a, 'user/reset/' . $a->uid . '/1797979110/abc/login'), 'sent', 'a reset link alone does not open DIPI');
  t_eq(dh_login_code_gate_action('user/reset/' . $a->uid . '/1797979110/abc/login'), 'page', 'opening the email link a second time waits too ...');
  $p = dh_login_code_pending();
  t_eq($p ? $p['return'] : NULL, '', '... and is not remembered as the page to go back to');
  $_GET['pass-reset-token'] = 'tok123';
  t_eq(dh_login_code_gate_action('user/' . $a->uid . '/edit'), 'page', 'the new-password page waits for the code');
  unset($_GET['pass-reset-token']);
  $p = dh_login_code_pending();
  t_eq($p ? array($p['return'], $p['return_query']) : NULL, array('user/' . $a->uid . '/edit', array('pass-reset-token' => 'tok123')),
    'after the code DIPI goes back to the new-password page with its one-time token');
  $_SESSION = array();
  lc_clear_mails();
  db_delete('flood')->condition('identifier', $a->uid)->execute();   // the codes above count towards the hourly limit

  echo "\nWebsite login from a new device: a code is emailed\n";
  t_eq(dh_login_code_on_login($a, 'user/login'), 'sent', 'code sent');
  t_eq(count(lc_mails()), 1, 'one email');
  $m = lc_last_mail();
  t_eq($m['to'], 'zzq-lc-person@example.com', "to the account's own email");
  $code = lc_code($m);
  t_ok(strlen($code) === 6, 'the email has a 6-digit code');
  t_ok($code === '' || strpos($m['subject'], $code) === FALSE, 'the code is not in the subject line');
  t_ok(strpos($m['body'], $a->name) !== FALSE, 'the email names the account');
  t_ok(stripos($m['body'], 'not you') !== FALSE, 'the email says what to do if it was not you');
  $p = dh_login_code_pending();
  t_eq($p ? $p['uid'] : NULL, (int) $a->uid, 'this login now waits for the code');
  t_ok($code === '' || strpos(serialize($_SESSION), $code) === FALSE, 'the code itself is not kept in the session');

  echo "\nWhile waiting, DIPI shows only the code page\n";
  t_eq(dh_login_code_gate_action('centre/7'), 'page', 'other pages go to the code page');
  $p = dh_login_code_pending();
  t_eq($p ? $p['return'] : NULL, 'centre/7', 'and DIPI remembers where the person was going');
  dh_login_code_gate_action('reports');
  $p = dh_login_code_pending();
  t_eq($p ? $p['return'] : NULL, 'centre/7', 'the first page asked for is kept');
  t_eq(dh_login_code_gate_action('login-code'), 'deliver', 'the code page is shown straight away (no other start-of-page check can send it elsewhere)');
  t_eq(dh_login_code_gate_action('user/logout'), 'allow', 'log out works');
  t_eq(dh_login_code_gate_action('dcv/courses'), 'json', 'app calls are refused');
  t_eq(dh_login_code_gate_action('api/dipi/anything'), 'json', 'API calls are refused');

  echo "\nTyping the code\n";
  $wrong = sprintf('%06d', ((int) $code + 1) % 1000000);
  t_eq(dh_login_code_check($wrong), 'wrong', 'a wrong code is refused');
  t_eq(dh_login_code_check(' ' . substr($code, 0, 3) . ' ' . substr($code, 3) . ' '), 'ok', 'the right code works (spaces ignored)');


  echo "\nFive wrong tries end the login\n";
  $_SESSION = array();
  dh_login_code_on_login($a, 'user/login');
  $code2 = lc_code(lc_last_mail());
  $res = array();
  for ($i = 1; $i <= 5; $i++) $res[] = dh_login_code_check(sprintf('%06d', ((int) $code2 + $i) % 1000000));
  t_eq($res, array('wrong', 'wrong', 'wrong', 'wrong', 'locked'), 'four wrong, the fifth locks');
  t_eq(dh_login_code_check($code2), 'locked', 'after that even the right code does not work');

  echo "\nAn old code does not work\n";
  $_SESSION = array();
  dh_login_code_on_login($a, 'user/login');
  $code3 = lc_code(lc_last_mail());
  $_SESSION['dh_login_code']['expires'] = REQUEST_TIME - 1;
  t_eq(dh_login_code_check($code3), 'expired', 'a code older than 15 minutes is refused');

  echo "\nA confirmed device is remembered for 30 days\n";
  $_SESSION = array();
  $_COOKIE = array();
  dh_login_code_trust($a->uid);
  $tok = isset($_COOKIE['DIPIDEV']) ? $_COOKIE['DIPIDEV'] : '';
  t_ok(strlen($tok) >= 32, 'the device gets a long random cookie');
  $row = db_query("select * from dh_login_device where ld_uid = :u", array(':u' => $a->uid))->fetchObject();
  t_ok($row && $row->ld_token_hash === hash('sha256', $tok), "only the cookie's hash is stored");
  t_ok($row && $row->ld_expires >= REQUEST_TIME + 29 * 86400 && $row->ld_expires <= REQUEST_TIME + 31 * 86400, 'remembered for 30 days');
  lc_clear_mails();
  t_eq(dh_login_code_on_login($a, 'user/login'), 'trusted', 'next login from that device: no code');
  t_ok(!lc_mails() && empty($_SESSION['dh_login_code']), 'no email, not waiting');

  $b = lc_make_user('zzq-lc-colleague@example.com');
  $user = $b;
  t_eq(dh_login_code_on_login($b, 'user/login'), 'sent', 'a colleague on the same computer still needs their own code');
  $_SESSION = array();
  dh_login_code_trust($b->uid);
  t_eq(isset($_COOKIE['DIPIDEV']) ? $_COOKIE['DIPIDEV'] : '', $tok, 'the same browser cookie is used for the colleague');

  $user = $a;
  $_SESSION = array();
  $_COOKIE['DIPIDEV'] = $tok . 'x';
  t_eq(dh_login_code_on_login($a, 'user/login'), 'sent', 'a changed cookie is not trusted');
  $_SESSION = array();
  $_COOKIE['DIPIDEV'] = $tok;
  db_update('dh_login_device')->fields(array('ld_expires' => REQUEST_TIME - 1))->condition('ld_uid', $a->uid)->execute();
  t_eq(dh_login_code_on_login($a, 'user/login'), 'sent', 'after 30 days the code is asked again');

  echo "\nNo more than 5 codes an hour for one account\n";
  $c = lc_make_user('zzq-lc-many@example.com');
  $user = $c;
  $r = array();
  for ($i = 0; $i < 6; $i++) { $_SESSION = array(); $r[] = dh_login_code_on_login($c, 'user/login'); }
  t_eq($r, array('sent', 'sent', 'sent', 'sent', 'sent', 'throttled'), 'the sixth in an hour is refused');
  t_eq(dh_login_code_gate_action('centre/7'), 'page', 'and that login still cannot open DIPI');

  echo "\nAn account with no email cannot get past\n";
  $d = lc_make_user('');
  $user = $d;
  $_SESSION = array();
  lc_clear_mails();
  t_eq(dh_login_code_on_login($d, 'user/login'), 'nomail', 'no email address: no code can be sent');
  t_ok(!lc_mails(), 'nothing sent');
  t_eq(dh_login_code_gate_action('centre/7'), 'page', 'the code page explains (ask the registrar to add an email)');

  echo "\nThe page shows the email address partly hidden\n";
  t_eq(dh_login_code_mask_mail('abcdef@gmail.com'), 'a*****@g****.com', 'a*****@g****.com');

  echo "\nSwitching the feature off lets waiting logins through\n";
  $conf['dh_login_code_enabled'] = 0;
  t_eq(dh_login_code_gate_action('centre/7'), 'allow', 'nothing is blocked when switched off');
  t_ok(empty($_SESSION['dh_login_code']), 'and the waiting state is cleared');

  echo "\nWired into DIPI\n";
  $items = dh_manageapp_menu();
  t_ok(isset($items['login-code']), 'the code page has a route');
  t_ok(function_exists('dh_manageapp_user_login') && function_exists('dh_manageapp_mail'), 'login and email hooks exist');
  module_implements('init', FALSE, TRUE);
  $impl = module_implements('init');
  t_eq($impl ? reset($impl) : NULL, 'dh_manageapp', 'the code check runs before other start-of-page checks');
});

$GLOBALS['user'] = $GLOBALS['lc_saved_user'];
$_SESSION = array();
t_done();
