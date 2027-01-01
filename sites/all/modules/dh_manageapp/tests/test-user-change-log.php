<?php
// Account change log (owner 1 Jan 2027, "fix the account change log on local"). Every save of a DIPI login writes one
// line to dh_log (l_module 'user') and the system log (type 'User Updated'): who saved it, and WHAT changed - login
// name, email, password, roles, Active/Blocked. Before, the change text was always empty (it was worked out before
// Drupal had copied the new values onto the account) and a new account was logged without its number.
// Made-up accounts in a rolled-back transaction; email goes to Drupal's test mail collector, nothing is sent.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-user-change-log.php
require __DIR__ . '/lib.php';

global $conf, $user;
$conf['mail_system'] = array('default-system' => 'TestingMailSystem');   // capture, never send
$conf['user_mail_status_activated_notify'] = FALSE;
$conf['user_mail_status_blocked_notify'] = FALSE;
$GLOBALS['ucl_saved_user'] = $user;

function ucl_make_editor() {
  $uid = db_next_id(db_query('SELECT MAX(uid) FROM {users}')->fetchField());
  db_insert('users')->fields(array('uid' => $uid, 'name' => 'zzq-ucl-ed-' . $uid, 'pass' => 'not-a-real-hash',
    'mail' => 'ed' . $uid . '@example.invalid', 'init' => '', 'status' => 1, 'created' => REQUEST_TIME))->execute();
  return user_load($uid, TRUE);
}
function ucl_as($account) { $GLOBALS['user'] = $account; drupal_static_reset('user_access'); }
function ucl_log($uid) {
  return db_query("select l_user, l_event, l_msg from dh_log where l_module = 'user' and l_identifier = :u order by l_id desc limit 1", array(':u' => $uid))->fetchObject();
}
function ucl_wd($uid, $w0) {
  $r = db_query("select message, variables from watchdog where type = 'User Updated' and wid > :w order by wid desc limit 1", array(':w' => $w0))->fetchObject();
  if (!$r) return '';
  $v = @unserialize($r->variables);
  return is_array($v) ? strtr($r->message, array_map('strval', array_filter($v, 'is_scalar'))) : $r->message;
}
function ucl_rid($name) { $r = user_role_load_by_name($name); return $r ? (int) $r->rid : 0; }

t_in_txn(function () {
  $ed = ucl_make_editor();
  ucl_as($ed);
  $deo = ucl_rid('Data Entry Operator'); $vo = ucl_rid('View Only');
  t_ok($deo && $vo, 'the roles used here exist');

  echo "A new account\n";
  $w0 = (int) db_query("select max(wid) from watchdog")->fetchField();
  $ok = TRUE;
  try {
    $acc = user_save(drupal_anonymous_user(), array('name' => 'zzq-ucl-new-' . REQUEST_TIME, 'mail' => 'new' . REQUEST_TIME . '@example.invalid',
      'pass' => 'Made-up-pw1!', 'status' => 1, 'roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user', $deo => 'Data Entry Operator')));
  } catch (Throwable $e) { $ok = FALSE; $acc = NULL; }
  t_ok($ok && $acc && $acc->uid > 0, 'saved without an error');
  $l = $acc ? ucl_log($acc->uid) : NULL;
  t_ok($l !== NULL && $l !== FALSE, 'logged under the new account number');
  t_eq($l ? (int) $l->l_user : 0, (int) $ed->uid, 'logged with who created it');
  t_eq($l ? $l->l_event : '', 'user create', 'marked as a new account');
  t_ok($l && strpos($l->l_msg, 'Account created') !== FALSE && strpos($l->l_msg, 'Active') !== FALSE && strpos($l->l_msg, 'Data Entry Operator') !== FALSE,
    'says account created, Active, with its roles');
  $wd = $acc ? ucl_wd($acc->uid, $w0) : '';
  t_ok($acc && strpos($wd, 'User Updated ' . $acc->uid) === 0 && strpos($wd, 'Account created') !== FALSE, 'system log line names the account and the change');
  if (!$acc) return;

  echo "Blocking\n";
  $acc = user_save(user_load($acc->uid, TRUE), array('status' => 0));
  $l = ucl_log($acc->uid);
  t_eq((int) $l->l_user, (int) $ed->uid, 'who blocked it');
  t_eq($l->l_event, 'user update', 'marked as a change');
  t_ok(strpos($l->l_msg, 'Status changed from Active to Blocked') !== FALSE, 'says Active -> Blocked');

  echo "Roles\n";
  $a = user_load($acc->uid, TRUE);
  $acc = user_save($a, array('roles' => $a->roles + array($vo => 'View Only')));
  $l = ucl_log($acc->uid);
  t_ok(strpos($l->l_msg, 'Roles added: View Only') !== FALSE && strpos($l->l_msg, 'removed') === FALSE, 'a role added is named');
  $a = user_load($acc->uid, TRUE);
  $r = $a->roles; unset($r[$deo]);
  $acc = user_save($a, array('roles' => $r));
  t_ok(strpos(ucl_log($acc->uid)->l_msg, 'Roles removed: Data Entry Operator') !== FALSE, 'a role removed is named');
  $a = user_load($acc->uid, TRUE);
  $acc = user_save($a, array('roles' => $a->roles, 'roles_change' => array($deo => $deo, $vo => 0)));   // the Roles boxes centre staff see
  $m = ucl_log($acc->uid)->l_msg;
  t_ok(strpos($m, 'Roles added: Data Entry Operator') !== FALSE && strpos($m, 'Roles removed: View Only') !== FALSE, 'the delegated Roles boxes are logged too');

  echo "Name, email, password\n";
  $a = user_load($acc->uid, TRUE);
  $old_name = $a->name; $old_mail = $a->mail;
  $acc = user_save($a, array('name' => $old_name . '-x', 'mail' => 'x' . $old_mail, 'pass' => 'Another-pw2!'));
  $m = ucl_log($acc->uid)->l_msg;
  t_ok(strpos($m, "Login name changed from '$old_name' to '$old_name-x'") !== FALSE, 'login name change');
  t_ok(strpos($m, "Email changed from '$old_mail' to 'x$old_mail'") !== FALSE, 'email change');
  t_ok(strpos($m, 'Password changed') !== FALSE && strpos($m, 'Another-pw2') === FALSE, 'password change noted, the password itself never');
  t_ok(strpos($m, 'Status') === FALSE && strpos($m, 'Roles') === FALSE, 'only what changed is listed');

  echo "A save that changes nothing\n";
  $acc = user_save(user_load($acc->uid, TRUE), array());
  t_eq(ucl_log($acc->uid)->l_msg, 'No change to login name, email, password, roles or status', 'says nothing changed');
});
$GLOBALS['user'] = $GLOBALS['ucl_saved_user'];

echo "Code\n";
$src = file_get_contents(__DIR__ . '/../dh_manageapp.module');
t_ok(strpos($src, 'function dh_manageapp_user_insert(') !== FALSE, 'new accounts are logged after they get their number');
t_done();
