<?php
// AT Portal first login: only through "Request new password", only for an Active teacher with a valid email.
// The login form must never make an account or log anyone in (an empty password used to do both).
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-atportal-first-login.php
require __DIR__ . '/lib.php';
module_load_include('inc', 'user', 'user.pages');	// the /user/password page loads it too (normal reset check)
global $conf, $user;
$conf['mail_system'] = array('default-system' => 'TestingMailSystem');
$conf['dh_login_code_enabled'] = 0;
$saved_user = $user;

function fl_teacher($code, $status, $email) {
  $cols = db_query("desc dh_teacher")->fetchCol();
  $row = array('t_code' => $code, 't_gender' => 'M', 't_status' => $status, 't_f_name' => 'Zzqtest', 't_l_name' => 'Teacher',
    't_email' => $email, 't_year_appointed' => '2001', 't_created_by' => 1, 't_updated_by' => 1);
  return (int) db_insert('dh_teacher')->fields(array_intersect_key($row, array_flip($cols)))->execute();
}
function fl_uid($name) { return (int) db_query("select uid from users where name = :n", array(':n' => $name))->fetchField(); }
function fl_mails() { return variable_get('drupal_test_email_collector', array()); }
function fl_reset_forms() { drupal_static_reset('form_set_error'); drupal_static_reset('drupal_get_messages'); $_SESSION['messages'] = array(); }
function fl_anon() { $GLOBALS['user'] = drupal_anonymous_user(); }
function fl_login($name, $pass) {
  fl_reset_forms(); fl_anon();
  $fs = array('values' => array('name' => $name, 'pass' => $pass, 'op' => t('Log in')));
  drupal_form_submit('user_login', $fs);
  $logged_in = !empty($GLOBALS['user']->uid);
  fl_anon();
  return $logged_in;
}
function fl_reset($name) {
  fl_reset_forms(); fl_anon();
  $fs = array('values' => array('name' => $name, 'op' => t('E-mail new password')));
  drupal_form_submit('user_pass', $fs);
  $errors = form_get_errors();
  $logged_in = !empty($GLOBALS['user']->uid);
  fl_anon();
  return array('errors' => $errors ? implode(' ', array_map('strip_tags', $errors)) : '', 'logged_in' => $logged_in);
}

t_in_txn(function () {
  variable_set('drupal_test_email_collector', array());
  fl_teacher('ZZQF1', 'Active', 'zzqf1@example.com');
  fl_teacher('ZZQF2', 'Active', '');
  fl_teacher('ZZQF3', 'Inactive', 'zzqf3@example.com');
  fl_teacher('ZZQF4', 'Deceased', 'zzqf4@example.com');
  fl_teacher('ZZQF5', 'Active', 'not-an-email');
  fl_teacher('ZZQF6', 'Training', 'zzqf6@example.com');
  fl_teacher('ZZQF7', 'Active', ' zzqf7@example.com ');
  fl_teacher('ZZQF8', 'Active', 'zzqf8@example.com');

  echo "Login form never makes an account\n";
  foreach (array('' => 'empty password', '0' => 'password 0', '2001' => 'the appointment year', 'wrong' => 'a wrong password') as $pass => $what) {
    $in = fl_login('ZZQF1.M', (string) $pass);
    t_ok(!$in, "login with $what does not log in");
    t_eq(fl_uid('ZZQF1.M'), 0, "login with $what makes no account");
  }
  t_ok(!fl_login('ZZQF3.M', ''), 'Inactive teacher, empty password: not logged in');
  t_eq(fl_uid('ZZQF3.M'), 0, 'Inactive teacher, empty password: no account');
  t_eq(count(fl_mails()), 0, 'login tries send no email');
  foreach (array('user_login', 'user_login_block') as $fid) {
    fl_anon(); $f = drupal_get_form($fid);
    t_ok(in_array('user_login_final_validate', (array) $f['#validate'], TRUE), "$fid built with Drupal's own checks");
    t_ok(!in_array('dh_atportal_login_validate', (array) $f['#validate'], TRUE), "$fid has no AT Portal first-login check");
  }

  $f = drupal_get_form('user_pass');
  t_eq(array_slice((array) $f['#validate'], 0, 2), array('dh_atportal_passreset_validate', 'user_pass_validate'), 'user_pass: AT Portal check runs first, then the normal one');

  echo "Request new password: refused for teachers who must not get an account\n";
  foreach (array('ZZQF2.M' => 'Active, no email', 'ZZQF3.M' => 'Inactive', 'ZZQF4.M' => 'Deceased', 'ZZQF5.M' => 'Active, email not valid',
      'ZZQF6.M' => 'Training', 'ZZQNOBODY.M' => 'not a teacher', '' => 'empty name') as $name => $what) {
    $r = fl_reset($name);
    t_eq(fl_uid($name), 0, "$what: no account made");
    if ($name !== '') t_eq($r['errors'], '', "$what: same answer as for any name (Drupal never says which names exist)");
    t_ok(!$r['logged_in'], "$what: nobody logged in");
  }
  t_eq(count(fl_mails()), 0, 'refused requests send no email');

  echo "Request new password: an Active teacher with an email gets an account and a link\n";
  $r = fl_reset('ZZQF1.M');
  $uid = fl_uid('ZZQF1.M');
  t_ok($uid > 0, 'account made');
  t_eq($r['errors'], '', 'no form error');
  t_ok(!$r['logged_in'], 'nobody logged in by the request');
  $a = user_load($uid, TRUE);
  t_eq($a ? $a->mail : NULL, 'zzqf1@example.com', 'account email = teacher email');
  t_eq($a ? (int) $a->status : NULL, 1, 'account active');
  t_ok($a && in_array('AT Portal', $a->roles, TRUE), 'account has the AT Portal role');
  t_eq(count($a ? $a->roles : array()), 2, 'only authenticated + AT Portal roles');
  t_eq(db_query("select module from authmap where uid = :u", array(':u' => $uid))->fetchField(), 'dh_atportal', 'marked as made by the AT Portal first login');
  $m = fl_mails();
  t_eq(count($m), 1, 'one email sent');
  $last = end($m);
  t_eq($last ? $last['to'] : NULL, 'zzqf1@example.com', 'email goes to the teacher email');
  t_ok($last && strpos(is_array($last['body']) ? implode("\n", $last['body']) : $last['body'], '/user/reset/' . $uid . '/') !== FALSE, 'email holds a one-time login link for the new account');
  t_ok(user_check_password('2001', $a) === FALSE && user_check_password('', $a) === FALSE, 'account password is not the year and not empty');

  echo "Same request again: no second account, normal reset email\n";
  $r = fl_reset('ZZQF1.M');
  t_eq((int) db_query("select count(*) from users where name = 'ZZQF1.M'")->fetchField(), 1, 'still one account');
  t_eq(count(fl_mails()), 2, 'one more reset email (normal Drupal reset)');
  t_ok(!fl_login('ZZQF1.M', ''), 'account now exists: empty password still does not log in');

  echo "Capital and small letters, spaces around the email\n";
  $r = fl_reset('zzqf8.m');
  t_ok(fl_uid('zzqf8.m') > 0, 'small-letter code works (account made)');
  t_eq(count(fl_mails()), 3, 'its email sent');
  $r = fl_reset('ZZQF7.M');
  $a7 = user_load(fl_uid('ZZQF7.M'), TRUE);
  t_eq($a7 ? $a7->mail : NULL, 'zzqf7@example.com', 'spaces around the teacher email are trimmed');

  echo "Too many reset requests from one network: no account made\n";
  fl_teacher('ZZQF9', 'Active', 'zzqf9@example.com');
  for ($i = 0; $i < variable_get('user_pass_reset_ip_limit', 50); $i++) flood_register_event('pass_reset_ip', 3600);
  $n0 = count(fl_mails());
  $r = fl_reset('ZZQF9.M');
  t_eq(fl_uid('ZZQF9.M'), 0, 'over the per-network limit: no account made');
  t_eq(count(fl_mails()), $n0, 'over the per-network limit: no email');
  db_delete('flood')->condition('event', 'pass_reset_ip')->execute();

  echo "An existing account is left alone\n";
  $other = user_save(drupal_anonymous_user(), array('name' => 'ZZQF2.M', 'mail' => 'zzqf2-own@example.com', 'pass' => user_password(), 'status' => 1));
  $r = fl_reset('ZZQF2.M');
  $o = user_load($other->uid, TRUE);
  t_ok(!in_array('AT Portal', $o->roles, TRUE), 'existing account gets no AT Portal role');
  t_eq($o->mail, 'zzqf2-own@example.com', 'existing account keeps its own email');
  t_eq((int) db_query("select count(*) from authmap where uid = :u", array(':u' => $other->uid))->fetchField(), 0, 'existing account not marked');
});

$GLOBALS['user'] = $saved_user;
t_done();
