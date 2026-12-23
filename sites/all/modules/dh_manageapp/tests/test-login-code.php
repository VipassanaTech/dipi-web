<?php
// Login code for new devices (owner, 23 Dec 2026): a person who logs in on
// the website from a computer or phone DIPI does not know gets a 6-digit code by email and must type it before DIPI
// opens. A confirmed device is remembered until it is removed (Known devices tab). Server accounts (API roles) skip it, but only when they log in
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
  $_SERVER['HTTP_USER_AGENT'] = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36';
  t_eq(dh_login_code_on_login($a, 'user/login'), 'sent', 'code sent');
  unset($_SERVER['HTTP_USER_AGENT']);
  t_eq(count(lc_mails()), 1, 'one email');
  $m = lc_last_mail();
  t_eq($m['to'], 'zzq-lc-person@example.com', "to the account's own email");
  $code = lc_code($m);
  t_ok(strlen($code) === 6, 'the email has a 6-digit code');
  t_ok($code === '' || strpos($m['subject'], $code) === FALSE, 'the code is not in the subject line');
  t_ok(strpos($m['body'], $a->name) !== FALSE, 'the email names the account');
  t_ok(stripos($m['body'], 'not you') !== FALSE, 'the email says what to do if it was not you');
  $flat = preg_replace('/\s+/', ' ', $m['body']);   // email lines are wrapped at ~77 characters
  t_ok(strpos($flat, 'with your password, from Chrome on Windows') !== FALSE, 'the email names the device the password was typed on');
  t_ok(strpos($flat, 'Is this you?') !== FALSE, 'the email asks "Is this you?"');
  t_ok(strpos($flat, 'someone else has your DIPI password') !== FALSE && strpos($flat, 'strong one that you do not use anywhere else') !== FALSE,
    'if not: someone else has the password, change it to a strong one');
  t_ok(stripos($flat, 'DIPI team') === FALSE, 'the email does not say to tell the DIPI team');
  $um = array('body' => array());
  dh_login_code_mail($um, array('account' => $a, 'code' => '123456', 'minutes' => 15, 'ip' => '203.0.113.5', 'device' => dh_login_code_device_name('Mozilla/5.0')));
  t_ok(strpos(implode(' ', $um['body']), 'with your password, from an unknown browser (') !== FALSE, 'a browser DIPI cannot name: "from an unknown browser"');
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

  echo "\nGuesses sent at the same moment are each counted before they are checked\n";
  $g = lc_make_user('zzq-lc-burst@example.com');
  $user = $g;
  $_SESSION = array();
  dh_login_code_on_login($g, 'user/login');
  $gc = lc_code(lc_last_mail());
  $snap = $_SESSION;   // requests sent at the same moment all start from this same session
  $res = array();
  for ($i = 1; $i <= 10; $i++) { $_SESSION = $snap; $res[] = dh_login_code_check(sprintf('%06d', ((int) $gc + $i) % 1000000)); }
  t_eq(array_count_values($res), array('wrong' => 10), 'ten wrong guesses at once: each one is checked and counted');
  $_SESSION = $snap;
  t_eq(dh_login_code_check($gc), 'locked', 'the eleventh try in the hour is refused without being checked, even the right code');
  t_eq((int) db_query("select count(*) from flood where event = 'dh_login_code_try' and identifier = :u", array(':u' => (string) $g->uid))->fetchField(), 11,
    'every try is counted before it is checked');

  echo "\nNo more than 20 tries a day for one account\n";
  $dd = lc_make_user('zzq-lc-day@example.com');
  $user = $dd;
  for ($i = 0; $i < 20; $i++)
    db_insert('flood')->fields(array('event' => 'dh_login_code_try', 'identifier' => (string) $dd->uid, 'timestamp' => REQUEST_TIME - 7200, 'expiration' => REQUEST_TIME + 79200))->execute();
  $_SESSION = array();
  dh_login_code_on_login($dd, 'user/login');
  t_eq(dh_login_code_check(lc_code(lc_last_mail())), 'locked', '20 tries earlier today: even the right code is refused');

  $h = lc_make_user('zzq-lc-clear@example.com');
  $user = $h;
  $_SESSION = array();
  dh_login_code_on_login($h, 'user/login');
  $hc = lc_code(lc_last_mail());
  dh_login_code_check(sprintf('%06d', ((int) $hc + 1) % 1000000));
  t_eq(dh_login_code_check($hc), 'ok', 'after one wrong try the right code works');
  t_eq((int) db_query("select count(*) from flood where event = 'dh_login_code_try' and identifier = :u", array(':u' => (string) $h->uid))->fetchField(), 0,
    'and the right code clears the count of tries');
  $user = $a;

  echo "\nAn old code does not work\n";
  $_SESSION = array();
  dh_login_code_on_login($a, 'user/login');
  $code3 = lc_code(lc_last_mail());
  $_SESSION['dh_login_code']['expires'] = REQUEST_TIME - 1;
  db_update('dh_login_code_sent')->fields(array('lcs_expires' => REQUEST_TIME - 1))->condition('lcs_uid', $a->uid)->execute();
  t_eq(dh_login_code_check($code3), 'expired', 'a code older than 15 minutes is refused');

  echo "\nThe email can be slow: a code from an earlier email still works\n";
  $s = lc_make_user('zzq-lc-slow@example.com');
  $user = $s;
  $_SESSION = array();
  dh_login_code_on_login($s, 'user/login');
  $s1 = lc_code(lc_last_mail());
  $_SESSION = array();   // logged out and in again before the first email came
  dh_login_code_on_login($s, 'user/login');
  $s2 = lc_code(lc_last_mail());
  t_ok($s1 !== '' && $s2 !== '' && $s1 !== $s2, 'logging in again sends a second, different code');
  $stored = serialize(db_query("select * from dh_login_code_sent where lcs_uid = :u", array(':u' => $s->uid))->fetchAll());
  t_ok(strpos($stored, $s1) === FALSE && strpos($stored, $s2) === FALSE && strpos($stored, _dh_login_code_hash($s->uid, $s1)) !== FALSE,
    'only keyed hashes of the codes are stored, not the codes');
  t_eq(dh_login_code_check($s1), 'ok', 'the code from the first email works in the second login');
  t_eq((int) db_query("select count(*) from dh_login_code_sent where lcs_uid = :u", array(':u' => $s->uid))->fetchField(), 0,
    'once a code is used, all codes of that account are removed');
  $_SESSION = array();
  dh_login_code_on_login($s, 'user/login');
  t_eq(dh_login_code_check($s2), 'wrong', 'so the code from the other email no longer works');

  $r = lc_make_user('zzq-lc-resend@example.com');
  $user = $r;
  $_SESSION = array();
  dh_login_code_on_login($r, 'user/login');
  $r1 = lc_code(lc_last_mail());
  dh_login_code_start($r);   // "Send a new code"
  t_ok(lc_code(lc_last_mail()) !== $r1, '"Send a new code" sends a different code');
  t_eq(dh_login_code_check($r1), 'ok', 'and the code from the first email still works');

  $n = lc_make_user('zzq-lc-four@example.com');
  $user = $n;
  $four = array();
  for ($i = 0; $i < 4; $i++) { $_SESSION = array(); dh_login_code_on_login($n, 'user/login'); $four[] = lc_code(lc_last_mail()); }
  t_eq(dh_login_code_check($four[0]), 'wrong', 'only the last 3 codes work: the code from the first of 4 emails does not');
  t_eq(dh_login_code_check($four[1]), 'ok', 'the code from the second of 4 emails works');

  $x = lc_make_user('zzq-lc-other@example.com');
  $user = $x;
  $_SESSION = array();
  dh_login_code_on_login($x, 'user/login');
  $x1 = lc_code(lc_last_mail());
  $user = $s;
  $_SESSION = array();
  dh_login_code_on_login($s, 'user/login');
  t_eq(dh_login_code_check($x1), 'wrong', "another account's code never works");

  echo "\nA login that was waiting before this change still works\n";
  $o = lc_make_user('zzq-lc-old@example.com');
  $user = $o;
  $_SESSION = array('dh_login_code' => array('uid' => (int) $o->uid, 'status' => 'sent', 'hash' => _dh_login_code_hash($o->uid, '246810'),
    'expires' => REQUEST_TIME + 600, 'tries' => 0, 'sent' => REQUEST_TIME - 120, 'return' => '', 'return_query' => array()));
  t_eq(dh_login_code_check('246810'), 'ok', 'its code (kept only in its session) still works');
  $_SESSION['dh_login_code']['expires'] = REQUEST_TIME - 1;
  t_eq(dh_login_code_check('246810'), 'expired', 'but not after 15 minutes');

  echo "\nThe code page says the email can be slow\n";
  $user = $s;
  $_SESSION = array();
  dh_login_code_on_login($s, 'user/login');
  $form = drupal_get_form('dh_login_code_form');
  $msg = isset($form['msg']['#markup']) ? $form['msg']['#markup'] : '';
  t_ok(strpos($msg, 'The email can take 1–2 minutes') !== FALSE && strpos($msg, 'Spam') !== FALSE, 'the page says the email can take 1-2 minutes and to check Spam');
  t_ok(strpos($msg, 'any of the last 3 emails works') !== FALSE, 'and that the code from any of the last 3 emails works');
  $user = $a;

  echo "\nA confirmed device is remembered until it is removed\n";
  $_SESSION = array();
  $_COOKIE = array();
  dh_login_code_trust($a->uid);
  $tok = isset($_COOKIE['DIPIDEV']) ? $_COOKIE['DIPIDEV'] : '';
  t_ok(strlen($tok) >= 32, 'the device gets a long random cookie');
  $row = db_query("select * from dh_login_device where ld_uid = :u", array(':u' => $a->uid))->fetchObject();
  t_ok($row && $row->ld_token_hash === hash('sha256', $tok), "only the cookie's hash is stored");
  t_eq($row ? (int) $row->ld_expires : NULL, 0, 'no end date: kept until it is removed');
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

  echo "\nA second device does not push out the first\n";
  $k = lc_make_user('zzq-lc-known@example.com');
  $user = $k;
  $_SESSION = array();
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $k_pc = $_COOKIE['DIPIDEV'];
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $k_phone = $_COOKIE['DIPIDEV'];
  t_ok($k_phone !== $k_pc, 'the phone gets its own cookie');
  t_eq((int) db_query("select count(*) from dh_login_device where ld_uid = :u", array(':u' => $k->uid))->fetchField(), 2, 'both devices are remembered');
  $_COOKIE['DIPIDEV'] = $k_pc;
  t_eq(dh_login_code_on_login($k, 'user/login'), 'trusted', 'the computer is still known after the phone was added');

  echo "\nAn end date can still be set if ever wanted (dh_login_code_trust_days)\n";
  $conf['dh_login_code_trust_days'] = 30;
  $e = lc_make_user('zzq-lc-limited@example.com');
  $user = $e;
  $_SESSION = array();
  $_COOKIE = array();
  dh_login_code_trust($e->uid);
  $row = db_query("select * from dh_login_device where ld_uid = :u", array(':u' => $e->uid))->fetchObject();
  t_ok($row && $row->ld_expires >= REQUEST_TIME + 29 * 86400 && $row->ld_expires <= REQUEST_TIME + 31 * 86400, 'with a 30-day setting: remembered for 30 days');
  db_update('dh_login_device')->fields(array('ld_expires' => REQUEST_TIME - 1))->condition('ld_uid', $e->uid)->execute();
  t_eq(dh_login_code_on_login($e, 'user/login'), 'sent', 'and after that the code is asked again');
  unset($conf['dh_login_code_trust_days']);

  echo "\nKnown devices tab: each person sees their own\n";
  $adm = lc_make_user('zzq-lc-admin@example.com', 'administrator');
  $user = $k;
  t_ok(dh_login_code_devices_access($k), 'a person can open their own Known devices');
  t_ok(!dh_login_code_devices_access($a), "but not a colleague's");
  $user = $adm;
  t_ok(dh_login_code_devices_access($k), "an administrator can open anyone's");
  $user = drupal_anonymous_user();
  t_ok(!dh_login_code_devices_access($k), 'nobody when logged out');
  $user = $k;
  $conf['dh_login_code_enabled'] = 0;
  t_ok(!dh_login_code_devices_access($k), 'the tab is hidden while the login code is switched off');
  $conf['dh_login_code_enabled'] = 1;
  $list = dh_login_code_devices($k->uid);
  t_eq(count($list), 2, "the list has this person's 2 devices");
  $only_k = TRUE;
  foreach ($list as $d) $only_k = $only_k && (int) $d->ld_uid === (int) $k->uid;
  t_ok($only_k, "and nobody else's");
  t_eq(dh_login_code_device_name('Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36'), 'Chrome on Windows', 'device name: Chrome on Windows');
  t_eq(dh_login_code_device_name('Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36'), 'Chrome on Android', 'device name: Chrome on Android');
  t_eq(dh_login_code_device_name('Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Mobile/15E148 Safari/604.1'), 'Safari on iPhone', 'device name: Safari on iPhone');
  t_eq(dh_login_code_device_name('Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36 Edg/120.0.0.0'), 'Edge on Windows', 'device name: Edge on Windows');
  t_eq(dh_login_code_device_name(''), 'Unknown browser', 'device name: unknown');
  t_eq(dh_login_code_mask_ip('198.51.100.23'), '198.51.x.x', 'address shown partly hidden');
  t_eq(dh_login_code_mask_ip('2001:db8:1c3a:5::1'), '2001:db8:x', 'IPv6 address shown partly hidden');

  echo "\nRemove a device\n";
  $id_of = function ($uid, $tok) { return (int) db_query("select ld_id from dh_login_device where ld_uid = :u and ld_token_hash = :h", array(':u' => $uid, ':h' => hash('sha256', $tok)))->fetchField(); };
  $a_id = $id_of($a->uid, $tok);
  t_ok($a_id > 0, "(a colleague's device exists)");
  t_eq(dh_login_code_device_remove($k->uid, $a_id), 0, "the number of someone else's device removes nothing");
  t_eq($id_of($a->uid, $tok), $a_id, "the colleague's device is still there");
  t_eq(dh_login_code_device_remove($k->uid, $id_of($k->uid, $k_phone)), 1, 'removing the phone');
  $_SESSION = array();
  $_COOKIE['DIPIDEV'] = $k_phone;
  t_eq(dh_login_code_on_login($k, 'user/login'), 'sent', 'the removed phone needs a code again');
  $_SESSION = array();
  $_COOKIE['DIPIDEV'] = $k_pc;
  t_eq(dh_login_code_on_login($k, 'user/login'), 'trusted', 'the computer is still known');

  echo "\nRemoving a device logs the account out everywhere else\n";
  $sess = function ($uid, $sid) { db_insert('sessions')->fields(array('uid' => $uid, 'sid' => $sid, 'ssid' => '', 'hostname' => '203.0.113.9', 'timestamp' => REQUEST_TIME, 'cache' => 0, 'session' => ''))->execute(); };
  $sids = function ($uid) { return db_query("select sid from sessions where uid = :u order by sid", array(':u' => $uid))->fetchCol(); };
  $sess($k->uid, 'zzq-lc-keep'); $sess($k->uid, 'zzq-lc-other1'); $sess($k->uid, 'zzq-lc-other2'); $sess($a->uid, 'zzq-lc-colleague');
  t_eq(dh_login_code_end_other_sessions($k->uid, 'zzq-lc-keep'), 2, 'the 2 other logins of this account end');
  t_eq($sids($k->uid), array('zzq-lc-keep'), 'the login used to remove it stays');
  t_eq($sids($a->uid), array('zzq-lc-colleague'), "a colleague's login is untouched");
  t_eq(dh_login_code_end_other_sessions(0, ''), 0, 'never touches logged-out visitors');

  echo "\nAn administrator removes someone's device (the confirm page)\n";
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $k_tab = $_COOKIE['DIPIDEV'];
  $user = $adm;
  $fs = array('values' => array('confirm' => 1, 'op' => 'Remove'));
  drupal_form_submit('dh_login_code_device_remove_form', $fs, $k, $id_of($k->uid, $k_tab));
  t_eq($id_of($k->uid, $k_tab), 0, 'the device is removed');
  t_eq($sids($k->uid), array(), 'and that person is logged out everywhere');
  t_eq($sids($a->uid), array('zzq-lc-colleague'), "a colleague's login is untouched");
  t_ok($id_of($k->uid, $k_pc) > 0, "the person's other device stays known");

  echo "\nRemove all other devices\n";
  $user = $k;
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $_COOKIE['DIPIDEV'] = $k_pc;
  t_eq(dh_login_code_device_remove_others($k->uid, hash('sha256', $k_pc)), 2, 'the 2 other devices are removed');
  t_eq(db_query("select ld_token_hash from dh_login_device where ld_uid = :u", array(':u' => $k->uid))->fetchCol(), array(hash('sha256', $k_pc)), 'only this device stays');

  echo "\nChanging the password removes the other devices\n";
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $_COOKIE['DIPIDEV'] = $k_pc;
  $changed = clone $k;
  $changed->original = clone $k;
  $changed->pass = 'zzq-a-new-hash';
  $edit = array();
  $user = $k;
  db_insert('dh_login_code_sent')->fields(array('lcs_uid' => $k->uid, 'lcs_hash' => _dh_login_code_hash($k->uid, '135790'), 'lcs_expires' => REQUEST_TIME + 600))->execute();
  dh_manageapp_user_update($edit, $changed, 'account');
  t_eq(db_query("select ld_token_hash from dh_login_device where ld_uid = :u", array(':u' => $k->uid))->fetchCol(), array(hash('sha256', $k_pc)), 'the person changed it: only the device used to change it stays');
  t_eq((int) db_query("select count(*) from dh_login_code_sent where lcs_uid = :u", array(':u' => $k->uid))->fetchField(), 0, 'and codes emailed for the old password stop working');
  $user = $adm;
  dh_manageapp_user_update($edit, $changed, 'account');
  t_eq((int) db_query("select count(*) from dh_login_device where ld_uid = :u", array(':u' => $k->uid))->fetchField(), 0, 'an administrator changed it: all devices are removed');
  $_COOKIE = array();
  dh_login_code_trust($k->uid);
  $same = clone $k;
  $same->original = clone $k;
  dh_manageapp_user_update($edit, $same, 'account');
  t_eq((int) db_query("select count(*) from dh_login_device where ld_uid = :u", array(':u' => $k->uid))->fetchField(), 1, 'a save without a password change removes nothing');

  echo "\nThe code page box no longer says 30 days\n";
  $f = lc_make_user('zzq-lc-form@example.com');
  $user = $f;
  $_SESSION = array();
  $_COOKIE = array();
  dh_login_code_on_login($f, 'user/login');
  $form = drupal_get_form('dh_login_code_form');
  $title = isset($form['remember']['#title']) ? $form['remember']['#title'] : '';
  t_ok(strpos($title, 'Remember this computer or phone') === 0 && strpos($title, '30 days') === FALSE, 'box: "Remember this computer or phone (untick ...)"');
  $user = $a;
  $_SESSION = array();

  echo "\nNo more than 10 codes an hour for one account\n";
  $c = lc_make_user('zzq-lc-many@example.com');
  $user = $c;
  $r = array();
  for ($i = 0; $i < 11; $i++) { $_SESSION = array(); $r[] = dh_login_code_on_login($c, 'user/login'); }
  t_eq($r, array_merge(array_fill(0, 10, 'sent'), array('throttled')), 'the eleventh in an hour is refused');
  t_eq(dh_login_code_gate_action('centre/7'), 'page', 'and that login still cannot open DIPI');
  $last = lc_code(lc_last_mail());
  $form = drupal_get_form('dh_login_code_form');
  t_ok(isset($form['code']) && !isset($form['actions']['resend']), 'the code box is still shown (without "Send a new code")');
  t_ok(isset($form['msg']['#markup']) && strpos($form['msg']['#markup'], 'did not send a new one') !== FALSE, 'and the page says no new email was sent');
  t_eq(dh_login_code_check($last), 'ok', 'a code from an email sent before the limit still works');
  $_SESSION = array();
  t_eq(dh_login_code_on_login($c, 'user/login'), 'throttled', 'the limit still holds after that');
  $form = drupal_get_form('dh_login_code_form');
  t_ok(!isset($form['code']) && isset($form['msg']['#markup']) && strpos($form['msg']['#markup'], 'Too many login codes') !== FALSE,
    'with no code left from the last 15 minutes: "Too many login codes ... try again after an hour"');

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
  t_ok(isset($items['user/%user/devices']) && $items['user/%user/devices']['type'] == MENU_LOCAL_TASK
    && $items['user/%user/devices']['access callback'] == 'dh_login_code_devices_access', 'Known devices is a tab on the account page, own account or administrator');
  t_ok(isset($items['user/%user/devices/remove/%']) && isset($items['user/%user/devices/remove-others']), 'the two remove pages have routes');
  t_ok(function_exists('dh_manageapp_user_update'), 'the password-change hook exists');
  module_implements('init', FALSE, TRUE);
  $impl = module_implements('init');
  t_eq($impl ? reset($impl) : NULL, 'dh_manageapp', 'the code check runs before other start-of-page checks');
});

$GLOBALS['user'] = $GLOBALS['lc_saved_user'];
$_SESSION = array();
t_done();
