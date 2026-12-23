<?php
// AT app login code (owner, 23 Dec 2026): the AT Vipassana app asks for an emailed 6-digit code on a phone DIPI does
// not know yet. The app's server (vri-4) calls DIPI's check-cred with the sealed string
//   user|||password|||login_code|||device_token|||device_name   (the last 3 may be empty; old apps send only the first 2)
// and DIPI answers Success + Message (as before) + Status, and DeviceToken once the right code is typed.
// Also: a blocked DIPI login cannot log in to the app, at most 5 password tries in 6 hours (check-cred and update-cred),
// and a password change in the app removes the remembered phones.
// Made-up AT and key pair in a rolled-back transaction; email goes to Drupal's test mail collector, nothing is sent.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-atapp-login-code.php
require __DIR__ . '/lib.php';

global $conf;
$conf['mail_system'] = array('default-system' => 'TestingMailSystem');   // capture, never send
$pair = sodium_crypto_box_keypair();
$conf['sodium_key_pair_base64'] = sodium_bin2base64($pair, SODIUM_BASE64_VARIANT_ORIGINAL);
$GLOBALS['ap_pub'] = sodium_crypto_box_publickey($pair);

function ap_call($parts) {   // what vri-4 does: seal the parts and call check-cred
  $plain = implode('|||', $parts);
  return _check_cred(array('data' => sodium_bin2base64(sodium_crypto_box_seal($plain, $GLOBALS['ap_pub']), SODIUM_BASE64_VARIANT_ORIGINAL)));
}
function ap_change($parts) {
  return _update_cred(array('data' => sodium_bin2base64(sodium_crypto_box_seal(implode('|||', $parts), $GLOBALS['ap_pub']), SODIUM_BASE64_VARIANT_ORIGINAL)));
}
function ap_mails() { $m = variable_get('drupal_test_email_collector', array()); return is_array($m) ? $m : array(); }
function ap_last_mail() { $m = ap_mails(); return $m ? end($m) : array('to' => '', 'subject' => '', 'body' => ''); }
function ap_clear_mails() { variable_set('drupal_test_email_collector', array()); }
function ap_code() { $m = ap_last_mail(); return preg_match('/code is:\s*(\d{6})\b/', $m['body'], $x) ? $x[1] : ''; }
function ap_make_at($code, $mail, $pass) {
  $cols = db_query("desc dh_teacher")->fetchCol();
  $row = array('t_code' => $code, 't_gender' => 'M', 't_status' => 'Active', 't_f_name' => 'Zzqtest', 't_l_name' => 'Teacher', 't_created_by' => 1, 't_updated_by' => 1);
  db_insert('dh_teacher')->fields(array_intersect_key($row, array_flip($cols)))->execute();
  return user_save(drupal_anonymous_user(), array('name' => $code . '.M', 'mail' => $mail, 'pass' => $pass, 'status' => 1));
}
function ap_rows($table, $col, $uid) { return (int) db_query("select count(*) from $table where $col = :u", array(':u' => $uid))->fetchField(); }
function ap_wait() {   // pretend the last code email went out more than a minute ago (the app waits a minute between emails)
  db_update('dh_login_code_sent')->expression('lcs_expires', 'lcs_expires - 61')->execute();
}

t_in_txn(function () {
  global $conf;
  ap_clear_mails();
  $at = ap_make_at('ZZQ71', 'zzq71@example.com', 'Made-Up-Pass-71');
  $phone = 'Samsung SM-A515F, Android 13';

  echo "Switched off: the app logs in as today\n";
  $conf['dh_login_code_atapp'] = 0;
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71'));
  t_eq(array($r['Success'], $r['Status']), array(TRUE, 'OK'), 'right password: logged in (answer now also has a Status)');
  t_ok(!ap_mails(), 'no email');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Wrong-71'));
  t_eq(array($r['Success'], $r['Status'], $r['Message']), array(FALSE, 'FAIL', "Credentials don't match."), 'wrong password: refused as today');

  echo "\nSwitched off, but a test login listed in dh_login_code_atapp_test_users gets the code (for the app team's tests)\n";
  $tu = ap_make_at('ZZQ79', 'zzq79@example.com', 'Made-Up-Pass-79');
  $conf['dh_login_code_atapp_test_users'] = array('ZZQ79.M');
  $r = ap_call(array('ZZQ79.M', 'Made-Up-Pass-79', '', '', $phone));
  t_eq($r['Status'], 'CODE_NEEDED', 'the listed test login: code needed');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', '', $phone));
  t_eq($r['Status'], 'OK', 'everyone else: logged in as today');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71'));
  t_eq($r['Status'], 'OK', 'and old apps still work for everyone else');
  $conf['dh_login_code_atapp_test_users'] = array();
  ap_clear_mails();

  echo "\nSwitched on: a phone DIPI does not know gets a code by email\n";
  $conf['dh_login_code_atapp'] = 1;
  db_delete('flood')->condition('identifier', (string) $at->uid)->execute();
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Wrong-71', '', '', $phone));
  t_eq($r['Status'], 'FAIL', 'wrong password: refused');
  t_ok(!ap_mails(), 'and no code is sent (a code only after the right password)');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', '', $phone));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'CODE_NEEDED'), 'right password on a new phone: "code needed"');
  t_eq(isset($r['MaskedEmail']) ? $r['MaskedEmail'] : '', 'z****@e******.com', 'the answer gives the masked email');
  t_ok(strpos($r['Message'], 'z****@e******.com') !== FALSE, 'the Message names the masked email too');
  $m = ap_last_mail();
  $code = ap_code();
  t_eq($m['to'], 'zzq71@example.com', 'the code goes to the DIPI login email');
  t_ok(strlen($code) === 6, 'the email has a 6-digit code');
  $flat = preg_replace('/\s+/', ' ', $m['body']);
  t_ok(strpos($flat, 'from the AT Vipassana app (Samsung SM-A515F, Android 13) on ') !== FALSE, 'the email says it came from the AT app on that phone');
  t_ok(strpos($flat, 'network address') === FALSE, "no network address (it would be the app server's, not the phone's)");
  t_ok(strpos($flat, 'Is this you? Then type the code in the AT Vipassana app.') !== FALSE, 'the email says to type the code in the app');
  t_ok(!isset($r['DeviceToken']), 'no device token yet');

  echo "\nAsking again within a minute does not send another email\n";
  $n = count(ap_mails());
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', '', $phone));
  t_eq(array($r['Status'], count(ap_mails())), array('CODE_NEEDED', $n), 'second call at once: still "code needed", no new email');

  echo "\nTyping the code\n";
  $wrong = sprintf('%06d', ((int) $code + 1) % 1000000);
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', $wrong, '', $phone));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'WRONG_CODE'), 'a wrong code: refused');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Wrong-71', $code, '', $phone));
  t_eq($r['Status'], 'FAIL', 'the right code with a wrong password: refused (the password is checked every time)');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', ' ' . substr($code, 0, 3) . ' ' . substr($code, 3), '', $phone));
  t_eq(array($r['Success'], $r['Status']), array(TRUE, 'OK'), 'the right code (spaces ignored): logged in');
  $token = isset($r['DeviceToken']) ? $r['DeviceToken'] : '';
  t_ok(preg_match('/^[A-Za-z0-9_-]{43}$/', $token) === 1, 'and the answer gives a long random device token');
  $row = db_query("select * from dh_login_device where ld_uid = :u", array(':u' => $at->uid))->fetchObject();
  t_ok($row && $row->ld_token_hash === hash('sha256', $token), "DIPI keeps only the token's hash");
  t_eq($row ? $row->ld_agent : '', 'AT Vipassana app - Samsung SM-A515F, Android 13', 'the phone is named for the Known devices tab');
  t_eq(dh_login_code_device_name($row ? $row->ld_agent : ''), 'AT Vipassana app - Samsung SM-A515F, Android 13', 'and the tab shows that name');
  t_eq(ap_rows('dh_login_code_sent', 'lcs_uid', $at->uid), 0, 'the used code is removed');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', $code, '', $phone));
  t_ok($r['Status'] != 'OK', 'the same code does not work a second time');

  echo "\nThe remembered phone logs in without a code\n";
  ap_clear_mails();
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', $token, $phone));
  t_eq(array($r['Success'], $r['Status']), array(TRUE, 'OK'), 'password + device token: logged in');
  t_ok(!ap_mails(), 'no email');
  t_ok(!isset($r['DeviceToken']), 'no new token is handed out');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Wrong-71', '', $token, $phone));
  t_eq($r['Status'], 'FAIL', 'the device token never replaces the password');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', $token . 'x', $phone));
  t_eq($r['Status'], 'CODE_NEEDED', 'a changed token is not known: code needed');
  $other = ap_make_at('ZZQ72', 'zzq72@example.com', 'Made-Up-Pass-72');
  $r = ap_call(array('ZZQ72.M', 'Made-Up-Pass-72', '', $token, $phone));
  t_eq($r['Status'], 'CODE_NEEDED', "another AT cannot use this AT's device token");

  echo "\nA new code is checked against the right AT only\n";
  ap_wait();
  $r = ap_call(array('ZZQ72.M', 'Made-Up-Pass-72', '', '', $phone));
  $code72 = ap_code();
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', $code72, '', $phone));
  t_eq($r['Status'], 'WRONG_CODE', "another AT's code does not work");

  echo "\nA presented device token is never taken over: the right code always gets a NEW token\n";
  ap_wait();
  $r = ap_call(array('ZZQ72.M', 'Made-Up-Pass-72', '', '', $phone));
  $planted = str_repeat('A', 43);
  $r = ap_call(array('ZZQ72.M', 'Made-Up-Pass-72', ap_code(), $planted, $phone));
  t_ok($r['Status'] == 'OK' && isset($r['DeviceToken']) && $r['DeviceToken'] !== $planted, 'a token sent with the code is not kept: a new one is made');
  t_eq((int) db_query("select count(*) from dh_login_device where ld_token_hash = :h", array(':h' => hash('sha256', $planted)))->fetchField(), 0,
    'the sent token is not remembered');

  echo "\nOld apps (only user|||password) after switch-on\n";
  ap_wait();
  $n = count(ap_mails());
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71'));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'UPDATE_APP'), 'refused: the app must be updated');
  t_ok(strpos($r['Message'], 'update the AT Vipassana app') !== FALSE, 'the Message (what old apps show) says to update the app');
  t_eq(count(ap_mails()), $n, 'no email (an old app has no box for the code)');
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Wrong-71'));
  t_eq($r['Status'], 'UPDATE_APP', 'the same answer with a wrong password (an old app learns nothing about the password)');

  echo "\nA code that is too old\n";
  ap_wait();
  ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', '', $phone));
  $old = ap_code();
  db_update('dh_login_code_sent')->fields(array('lcs_expires' => REQUEST_TIME - 1))->condition('lcs_uid', $at->uid)->execute();
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', $old, '', $phone));
  t_eq($r['Status'], 'CODE_EXPIRED', 'refused: too old, ask for a new code');

  echo "\nToo many tries\n";
  $t = ap_make_at('ZZQ73', 'zzq73@example.com', 'Made-Up-Pass-73');
  ap_call(array('ZZQ73.M', 'Made-Up-Pass-73', '', '', $phone));
  $c73 = ap_code();
  for ($i = 1; $i <= 10; $i++) ap_call(array('ZZQ73.M', 'Made-Up-Pass-73', sprintf('%06d', ((int) $c73 + $i) % 1000000), '', $phone));
  $r = ap_call(array('ZZQ73.M', 'Made-Up-Pass-73', $c73, '', $phone));
  t_eq($r['Status'], 'TOO_MANY', 'after 10 wrong codes in an hour even the right code is refused');

  echo "\nToo many code emails\n";
  $e = ap_make_at('ZZQ74', 'zzq74@example.com', 'Made-Up-Pass-74');
  for ($i = 0; $i < 10; $i++) { ap_call(array('ZZQ74.M', 'Made-Up-Pass-74', '', '', $phone)); ap_wait(); }
  $last = ap_code();
  $n = count(ap_mails());
  $r = ap_call(array('ZZQ74.M', 'Made-Up-Pass-74', '', '', $phone));
  t_eq(array($r['Status'], count(ap_mails())), array('CODE_NEEDED', $n), 'the eleventh in an hour: no email, but earlier codes still work');
  t_ok(strpos($r['Message'], 'did not send a new one') !== FALSE, 'and the Message says so');
  $r = ap_call(array('ZZQ74.M', 'Made-Up-Pass-74', $last, '', $phone));
  t_eq($r['Status'], 'OK', 'a code from an earlier email works');
  $r = ap_call(array('ZZQ74.M', 'Made-Up-Pass-74', '', '', 'Another phone'));
  t_eq($r['Status'], 'TOO_MANY', 'with no code left from the last 15 minutes: too many code emails, try after an hour');

  echo "\nNo email address\n";
  $ne = ap_make_at('ZZQ75', '', 'Made-Up-Pass-75');
  ap_clear_mails();
  $r = ap_call(array('ZZQ75.M', 'Made-Up-Pass-75', '', '', $phone));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'NO_EMAIL'), 'no email on the DIPI login: refused, says to add an email');
  t_ok(!ap_mails(), 'nothing sent');

  echo "\nA blocked DIPI login cannot log in to the app\n";
  $b = ap_make_at('ZZQ76', 'zzq76@example.com', 'Made-Up-Pass-76');
  db_update('users')->fields(array('status' => 0))->condition('uid', $b->uid)->execute();
  $conf['dh_login_code_atapp'] = 0;
  $r = ap_call(array('ZZQ76.M', 'Made-Up-Pass-76'));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'BLOCKED'), 'right password but blocked: refused (even with the app code switched off)');
  $r = ap_call(array('ZZQ76.M', 'Made-Up-Wrong-76'));
  t_eq($r['Status'], 'FAIL', 'wrong password and blocked: just "wrong" (blocked is told only with the right password)');
  $r = ap_change(array('ZZQ76.M', 'Made-Up-Pass-76', 'Brand-New-Pass-6'));
  t_eq($r['Success'], FALSE, 'a blocked login cannot change the password in the app either');
  $conf['dh_login_code_atapp'] = 1;

  echo "\nAt most 5 password tries in 6 hours\n";
  $p = ap_make_at('ZZQ77', 'zzq77@example.com', 'Made-Up-Pass-77');
  $conf['dh_login_code_atapp'] = 0;
  $res = array();
  for ($i = 1; $i <= 5; $i++) { $r = ap_call(array('ZZQ77.M', 'Wrong-' . $i)); $res[] = $r['Status']; }
  t_eq($res, array_fill(0, 5, 'FAIL'), 'five wrong passwords: refused');
  $r = ap_call(array('ZZQ77.M', 'Made-Up-Pass-77'));
  t_eq(array($r['Success'], $r['Status']), array(FALSE, 'TOO_MANY'), 'the sixth try is refused without checking, even the right password');
  db_delete('flood')->condition('identifier', (string) $p->uid)->execute();
  ap_call(array('ZZQ77.M', 'Wrong-x'));
  $r = ap_call(array('ZZQ77.M', 'Made-Up-Pass-77'));
  t_eq($r['Status'], 'OK', 'the right password works');
  t_eq((int) db_query("select count(*) from flood where identifier = :u", array(':u' => (string) $p->uid))->fetchField(), 0, 'and clears the count');
  $res = array();
  for ($i = 1; $i <= 5; $i++) { $r = ap_change(array('ZZQ77.M', 'Wrong-' . $i, 'Brand-New-Pass-1')); $res[] = $r['Success']; }
  $r = ap_change(array('ZZQ77.M', 'Made-Up-Pass-77', 'Brand-New-Pass-1'));
  t_eq($r['Success'], FALSE, 'the app password change has the same limit (sixth try refused, even the right old password)');
  $conf['dh_login_code_atapp'] = 1;

  echo "\nA password change in the app needs this phone's device token, and removes the other phones\n";
  db_delete('flood')->condition('identifier', (string) $at->uid)->execute();
  ap_wait();
  ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', '', '', 'Second phone'));
  $r = ap_call(array('ZZQ71.M', 'Made-Up-Pass-71', ap_code(), '', 'Second phone'));
  $token2 = isset($r['DeviceToken']) ? $r['DeviceToken'] : '';
  t_ok($token2 !== '' && ap_rows('dh_login_device', 'ld_uid', $at->uid) == 2, 'the AT has two remembered phones');
  $r = ap_change(array('ZZQ71.M', 'Made-Up-Pass-71', 'Brand-New-Pass-2'));
  t_eq($r['Success'], FALSE, 'no device token (old app): refused');
  t_ok(strpos($r['Message'], 'update the AT Vipassana app') !== FALSE, 'and told to update the app');
  $r = ap_change(array('ZZQ71.M', 'Made-Up-Pass-71', 'Brand-New-Pass-2', str_repeat('B', 43)));
  t_eq($r['Success'], FALSE, 'a device token DIPI does not know: refused');
  t_ok(user_check_password('Made-Up-Pass-71', user_load($at->uid, TRUE)), 'and the password is not changed');
  $r = ap_change(array('ZZQ71.M', 'Made-Up-Pass-71', 'Brand-New-Pass-2', $token));
  t_eq($r['Success'], TRUE, "with this phone's device token: password changed");
  t_eq(ap_rows('dh_login_device', 'ld_uid', $at->uid), 1, 'the other phone is removed');
  $r = ap_call(array('ZZQ71.M', 'Brand-New-Pass-2', '', $token, $phone));
  t_eq($r['Status'], 'OK', 'this phone still logs in without a code');
  $r = ap_call(array('ZZQ71.M', 'Brand-New-Pass-2', '', $token2, 'Second phone'));
  t_eq($r['Status'], 'CODE_NEEDED', 'the other phone needs a code again');

  echo "\nPasswords with | in them (the extra parts are empty at first)\n";
  $pipe = ap_make_at('ZZQ78', 'zzq78@example.com', 'Pipe|Pass|');
  $conf['dh_login_code_atapp'] = 0;
  $r = ap_call(array('ZZQ78.M', 'Pipe|Pass|', '', '', $phone));
  t_eq($r['Status'], 'OK', 'a password ending in | works in the 5-part string');
  $r = ap_call(array('ZZQ78.M', 'Pipe|Pass|'));
  t_eq($r['Status'], 'OK', 'and in the old 2-part string');
  user_save(user_load($pipe->uid, TRUE), array('pass' => 'Plain-Pass-8'));   // (an OLD password ending in | is ambiguous in any version)
  $r = ap_change(array('ZZQ78.M', 'Plain-Pass-8', 'New|Pass|9', ''));
  t_ok($r['Success'] && user_check_password('New|Pass|9', user_load($pipe->uid, TRUE)), 'a new password ending in | is saved whole (with the token part)');
  $r = ap_change(array('ZZQ78.M', 'New|Pass|9', 'x|||y'));
  t_ok(!$r['Success'] && user_check_password('New|Pass|9', user_load($pipe->uid, TRUE)), 'old app, new password with ||| in it: refused, not saved cut short');
  $conf['dh_login_code_atapp'] = 1;

  echo "\nFormat\n";
  $r = ap_call(array('ZZQ71.M', 'Brand-New-Pass-2', '', '', $phone, 'extra'));
  t_eq($r['Success'], FALSE, 'six parts: refused');
  ap_wait();
  $odd = "Pixel\n<b>7</b>" . str_repeat('x', 300);
  ap_call(array('ZZQ71.M', 'Brand-New-Pass-2', '', '', $odd));
  $flat = preg_replace('/\s+/', ' ', ap_last_mail()['body']);
  $r = ap_call(array('ZZQ71.M', 'Brand-New-Pass-2', ap_code(), '', $odd));
  $row = (string) db_query("select ld_agent from dh_login_device where ld_uid = :u order by ld_id desc limit 1", array(':u' => $at->uid))->fetchField();
  t_ok($r['Status'] == 'OK' && strpbrk($row, "<>\n") === FALSE && strlen($row) <= strlen('AT Vipassana app - ') + 60,
    'an odd phone name is cleaned (no < > or new lines) and cut to 60 characters');
  t_ok(strpos($flat, '<b>') === FALSE, 'and it is cleaned in the email too');
});

t_done();
