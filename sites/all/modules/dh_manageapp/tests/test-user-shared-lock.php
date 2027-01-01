<?php
// Shared logins (owner 1 Jan 2027): "in case of multiple centers are mapped to the user, center admin should not be
// able to change the user in any way unless the center admin also have access to all the mapped center; just they can
// remove the mapping". One login works at every centre it is mapped to, so a block, role change, new email or new
// password made by one centre reaches the others. A non-administrator may change a login only when they look after
// every centre it is mapped to; otherwise the account page is view-only, the Users list actions refuse it, and a save
// from anywhere else is refused. Centre 0 (the template centre) and removed mappings do not count. The person's own
// account, administrators and system jobs (no one logged in) are not affected.
// Made-up accounts and centres in a rolled-back transaction; email goes to Drupal's test mail collector, nothing is sent.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-user-shared-lock.php
require __DIR__ . '/lib.php';
module_load_include('inc', 'user', 'user.pages');
module_load_include('inc', 'user', 'user.admin');

global $conf, $user;
$conf['mail_system'] = array('default-system' => 'TestingMailSystem');   // capture, never send
$conf['user_mail_status_activated_notify'] = FALSE;
$conf['user_mail_status_blocked_notify'] = FALSE;
$GLOBALS['usl_saved_user'] = $user;

function usl_make_user($role) {
  $uid = db_next_id(db_query('SELECT MAX(uid) FROM {users}')->fetchField());
  db_insert('users')->fields(array('uid' => $uid, 'name' => 'zzq-usl-' . $uid, 'pass' => 'not-a-real-hash',
    'mail' => 'usl' . $uid . '@example.invalid', 'init' => '', 'status' => 1, 'created' => REQUEST_TIME))->execute();
  if ($role !== '' && ($r = user_role_load_by_name($role)))
    db_insert('users_roles')->fields(array('uid' => $uid, 'rid' => $r->rid))->execute();
  return user_load($uid, TRUE);
}
function usl_map($uid, $centre, $deleted = 0) {
  db_insert('dh_user_center')->fields(array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => $deleted,
    'uc_unique' => $deleted ? NULL : 1, 'uc_created_by' => 1, 'uc_updated' => date('Y-m-d H:i:s'), 'uc_updated_by' => 1))->execute();
}
function usl_as($account) { $GLOBALS['user'] = $account; drupal_static_reset('user_access'); drupal_static_reset('dh_user_shared_outside'); }
function usl_name($c) { return db_query("select c_name from dh_center where c_id = :c", array(':c' => $c))->fetchField(); }
function usl_errors() { $e = form_get_errors(); return $e ? implode(' ', $e) : ''; }
function usl_clear_errors() { drupal_static_reset('form_set_error'); drupal_get_messages(); }
function usl_form($target) {
  $fs = array('build_info' => array('args' => array($target)));
  form_load_include($fs, 'inc', 'user', 'user.pages');
  return drupal_build_form('user_profile_form', $fs);
}
function usl_try_save($target, $edit) {
  try { user_save(user_load($target->uid, TRUE), $edit); return 'saved'; }
  catch (Throwable $e) { return 'refused: ' . $e->getMessage(); }
}

t_in_txn(function () {
  $A = t_make_centre(); $B = t_make_centre(); $C = t_make_centre();
  $editor = usl_make_user('Centre Admin');   // looks after A only
  usl_map($editor->uid, $A);
  usl_map($editor->uid, $B, 1);               // was at B once; that mapping was removed
  $shared = usl_make_user('Data Entry Operator');   // A and B
  usl_map($shared->uid, $A); usl_map($shared->uid, $B);
  $own = usl_make_user('Data Entry Operator');      // A only, plus the template centre and a removed C
  usl_map($own->uid, $A); usl_map($own->uid, 0); usl_map($own->uid, $C, 1);
  $both = usl_make_user('Centre Admin');            // looks after A and B
  usl_map($both->uid, $A); usl_map($both->uid, $B);
  $admin = usl_make_user('administrator');

  echo "Which centres block a change\n";
  usl_as($editor);
  t_eq(dh_user_shared_outside($shared), array($B => usl_name($B)), 'login also at a centre the editor does not look after: that centre');
  t_eq(dh_user_shared_outside($own), array(), 'login only at the editor\'s centre: free (template centre and removed mapping ignored)');
  t_eq(dh_user_shared_outside($editor), array(), 'the editor\'s own login: free');
  usl_as($both);
  t_eq(dh_user_shared_outside($shared), array(), 'editor who looks after every centre of the login: free');
  usl_as($admin);
  t_eq(dh_user_shared_outside($shared), array(), 'administrator: free');
  usl_as(drupal_anonymous_user());
  t_eq(dh_user_shared_outside($shared), array(), 'system job (no one logged in): free');

  echo "Account page\n";
  usl_as($editor);
  $f = usl_form(user_load($shared->uid, TRUE));
  t_ok(!empty($f['#disabled']), 'shared login: every box is view-only');
  t_ok(isset($f['actions']) && $f['actions']['#access'] === FALSE, 'shared login: no Save button');
  $note = isset($f['dh_shared_note']['#markup']) ? $f['dh_shared_note']['#markup'] : '';
  t_ok(strpos($note, check_plain(usl_name($B))) !== FALSE && strpos($note, 'User Mapping') !== FALSE && strpos($note, 'administrator') !== FALSE,
    'note names the other centre, says who can change it, and points to User Mapping');
  t_ok(strpos($note, check_plain(usl_name($A))) === FALSE, 'note does not list the editor\'s own centre');
  $f = usl_form(user_load($own->uid, TRUE));
  t_ok(empty($f['#disabled']) && !isset($f['dh_shared_note']) && (!isset($f['actions']['#access']) || $f['actions']['#access'] !== FALSE),
    'login only at the editor\'s centre: page works as before');
  usl_as($both);
  $f = usl_form(user_load($shared->uid, TRUE));
  t_ok(empty($f['#disabled']) && !isset($f['dh_shared_note']), 'editor who looks after every centre: page works as before');
  usl_as($admin);
  $f = usl_form(user_load($shared->uid, TRUE));
  t_ok(empty($f['#disabled']) && !isset($f['dh_shared_note']), 'administrator: page works as before');

  echo "Account page, sent anyway (a saved old page or a made-up post)\n";
  usl_as($editor);
  usl_clear_errors();
  $fs = array('build_info' => array('args' => array(user_load($shared->uid, TRUE))), 'values' => array('status' => 0, 'op' => t('Save')));
  form_load_include($fs, 'inc', 'user', 'user.pages');
  drupal_form_submit('user_profile_form', $fs, user_load($shared->uid, TRUE));
  t_ok(strpos(usl_errors(), 'other centres') !== FALSE, 'refused with the reason');
  t_eq((int) user_load($shared->uid, TRUE)->status, 1, 'still Active');

  echo "Users list (admin/people) actions\n";
  usl_as($editor);
  $form = array('#validate' => array('user_admin_account_validate'), 'accounts' => array('#options' => array($shared->uid => array(), $own->uid => array())));
  $fs = array();
  dh_manageapp_form_user_admin_account_alter($form, $fs, 'user_admin_account');
  t_ok(in_array('dh_user_shared_bulk_validate', $form['#validate'], TRUE), 'the list checks shared logins before any action');
  foreach (array('block', 'unblock', 'role_delegation_add_role-5', 'role_delegation_remove_role-5') as $op) {
    usl_clear_errors();
    $fs = array('values' => array('operation' => $op, 'accounts' => array($shared->uid => $shared->uid, $own->uid => $own->uid)));
    dh_user_shared_bulk_validate($form, $fs);
    $e = usl_errors();
    t_ok(strpos($e, $shared->name) !== FALSE && strpos($e, $own->name) === FALSE, "$op: refused, naming only the shared login");
  }
  usl_clear_errors();
  $fs = array('values' => array('operation' => 'block', 'accounts' => array($own->uid => $own->uid)));
  dh_user_shared_bulk_validate($form, $fs);
  t_eq(usl_errors(), '', 'a login only at the editor\'s centre: allowed');
  usl_as($both);
  usl_clear_errors();
  $fs = array('values' => array('operation' => 'block', 'accounts' => array($shared->uid => $shared->uid)));
  dh_user_shared_bulk_validate($form, $fs);
  t_eq(usl_errors(), '', 'editor who looks after every centre: allowed');
  usl_clear_errors();

  echo "Safety net in the save itself\n";
  usl_as($editor);
  $w0 = (int) db_query("select max(wid) from watchdog")->fetchField();
  foreach (array('status' => array('status' => 0), 'role' => array('roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user')),
                 'email' => array('mail' => 'other@example.invalid'), 'password' => array('pass' => 'Made-up-pw9!'),
                 'login name' => array('name' => 'zzq-usl-renamed')) as $what => $edit)
    t_ok(strpos(usl_try_save($shared, $edit), 'refused') === 0, "$what change by a centre that does not look after all its centres: refused");
  $s = user_load($shared->uid, TRUE);
  t_ok($s->status == 1 && $s->mail === $shared->mail && $s->name === $shared->name && $s->pass === $shared->pass && isset($s->roles[5]), 'nothing changed');
  // Core undoes the failed save, then writes the error (with our reason) to the system log.
  $w = db_query("select count(*) from watchdog where wid > :w and type = 'user' and variables like :m", array(':w' => $w0, ':m' => '%Change to account ' . $shared->uid . ' refused%'))->fetchField();
  t_ok($w >= 5, 'each refusal is in the system log, with the account number');
  t_eq(usl_try_save($own, array('status' => 0)), 'saved', 'login only at the editor\'s centre: saved');
  t_eq(usl_try_save($editor, array('mail' => 'self' . $editor->uid . '@example.invalid')), 'saved', 'the editor\'s own login: saved');
  usl_as($both);
  t_eq(usl_try_save($shared, array('mail' => 'b' . $shared->mail)), 'saved', 'editor who looks after every centre: saved');
  usl_as($admin);
  t_eq(usl_try_save($shared, array('status' => 0)), 'saved', 'administrator: saved');
  usl_as(drupal_anonymous_user());
  t_eq(usl_try_save($shared, array('status' => 1)), 'saved', 'system job: saved');
  usl_as($editor);
  $new = NULL;
  try { $new = user_save(drupal_anonymous_user(), array('name' => 'zzq-usl-new-' . REQUEST_TIME, 'mail' => 'n' . REQUEST_TIME . '@example.invalid', 'pass' => 'Made-up-pw8!', 'status' => 1)); }
  catch (Throwable $e) { $new = NULL; }
  t_ok($new && $new->uid > 0, 'a centre admin can still create a new login');

  echo "User Mapping still lets a centre remove its own mapping\n";
  $src = file_get_contents(__DIR__ . '/../dh_manageapp.module');
  $p = strpos($src, "function dh_manage_usermapping_handler");
  $body = $p === FALSE ? '' : substr($src, $p, strpos($src, "\nfunction ", $p + 10) - $p);
  t_ok($body !== '' && strpos($body, 'dh_user_shared_outside') === FALSE, 'User Mapping is not touched by this rule');
});
$GLOBALS['user'] = $GLOBALS['usl_saved_user'];
t_done();
