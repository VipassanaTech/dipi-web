<?php
// User Mapping and the Users page, for a staff member who has NO centre access (a new Centre Admin, or one whose
// centre access was removed). Both pages used to crash with a database error (an empty "uc_center in ()").
// They must now show an empty list with a clear message, and User Mapping must refuse saves.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-user-mapping-no-centre.php
// Made-up centre, users and mappings inside a rolled-back transaction.
require __DIR__ . '/lib.php';

echo "User Mapping and Users page for a user with no centre\n";

function um_as($uid) {
  $GLOBALS['user'] = (object) array('uid' => $uid, 'name' => "zzqmap$uid", 'roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user'));
  drupal_static_reset('user_access');
}
function um_user($name) {
  $uid = (int) db_next_id(db_query('select max(uid) from {users}')->fetchField());
  db_insert('users')->fields(array('uid' => $uid, 'name' => $name, 'pass' => 'zzqtest-no-login', 'mail' => "zzqtest-um-$uid@example.invalid",
    'created' => REQUEST_TIME, 'access' => 0, 'login' => 0, 'status' => 1, 'init' => ''))->execute();
  return $uid;
}
function um_map($uid, $centre, $deleted = 0) {
  db_insert('dh_user_center')->fields(array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => $deleted,
    'uc_unique' => $deleted ? NULL : 1, 'uc_created_by' => 0, 'uc_updated' => date('Y-m-d H:i:s'), 'uc_updated_by' => 0))->execute();
}
function um_sorted($a) { $a = array_values(array_unique(array_map('intval', $a))); sort($a); return $a; }
function um_warnings() { $m = drupal_get_messages('warning', TRUE); return isset($m['warning']) ? implode(' ', $m['warning']) : ''; }

$have_scope = function_exists('dh_usermapping_scope');
$have_reply = function_exists('dh_usermapping_no_centre_reply');
t_ok($have_scope, 'dh_usermapping_scope() exists (centres + users a non-administrator may manage)');
t_ok($have_reply, 'dh_usermapping_no_centre_reply() exists (the answer for a user with no centre)');

t_in_txn(function () use ($have_scope, $have_reply) {
  $tag = mt_rand(1000, 9999);
  $c = t_make_centre();
  $a = um_user("zzqmap{$tag}a");   // has the centre
  $b = um_user("zzqmap{$tag}b");   // has the centre
  $d = um_user("zzqmap{$tag}d");   // had the centre, access removed
  $e = um_user("zzqmap{$tag}e");   // created by a, no centre
  $n = um_user("zzqmap{$tag}n");   // had the centre, access removed: the user who used to get the crash
  um_map($a, $c); um_map($b, $c); um_map($d, $c, 1); um_map($n, $c, 1);
  db_insert('user_created_by_data')->fields(array('uid' => $e, 'creator_uid' => $a))->execute();

  if ($have_scope) {
    $s = dh_usermapping_scope($n);
    t_eq($s, array(array(), array()), 'scope of a user with no centre: no centres, no users (and no database error)');
    list($centres, $users) = dh_usermapping_scope($a);
    t_eq(um_sorted($centres), array($c), 'scope of a user with a centre: that centre only');
    t_eq(um_sorted($users), um_sorted(array($a, $b, $e)), 'scope users: the centre\'s users + the users they created, not removed ones');
  }
  if ($have_reply) {
    t_eq(dh_usermapping_no_centre_reply(array()), array('data' => array()), 'no-centre answer to a table load: an empty list');
    $r = dh_usermapping_no_centre_reply(array('action' => 'create'));
    t_ok(!empty($r['error']) && is_string($r['error']) && !isset($r['data']), 'no-centre answer to a save: an error message, nothing saved');
  }

  // The Users page.
  drupal_get_messages(NULL, TRUE);
  um_as($n);
  try {
    $html = dh_manage_users();
    t_ok(TRUE, 'Users page, no centre: opens without a database error');
    t_ok(strpos($html, 'Create User') !== FALSE, 'Users page, no centre: the page links are still shown');
    t_ok(stripos(um_warnings(), 'any centre') !== FALSE, 'Users page, no centre: says the user has no centre access yet');
  } catch (Throwable $ex) {
    t_ok(FALSE, 'Users page, no centre: opens without a database error (got: ' . substr($ex->getMessage(), 0, 80) . ')');
  }
  um_as($a);
  $html = dh_manage_users();
  t_ok(strpos($html, "zzqmap{$tag}b") !== FALSE && strpos($html, "zzqmap{$tag}a") !== FALSE, 'Users page, with a centre: lists the centre\'s users');
  t_ok(strpos($html, "zzqmap{$tag}d") === FALSE && strpos($html, "zzqmap{$tag}n") === FALSE, 'Users page, with a centre: not users whose access was removed');
  t_eq(um_warnings(), '', 'Users page, with a centre: no warning');

  // The User Mapping page.
  um_as($n);
  dh_manage_usermapping();
  t_ok(stripos(um_warnings(), 'any centre') !== FALSE, 'User Mapping page, no centre: says the user has no centre access yet');
  um_as($a);
  dh_manage_usermapping();
  t_eq(um_warnings(), '', 'User Mapping page, with a centre: no warning');

  // An administrator with no centre access of their own (this crashed the Users page for administrators).
  $admin_rid = db_query("select rid from role where name = 'administrator'")->fetchField();
  $deo_rid = db_query("select rid from role where name = 'Data Entry Operator'")->fetchField();
  $c2 = t_make_centre();
  um_map($b, $c2);   // b works at 2 centres
  db_insert('users_roles')->fields(array('uid' => $b, 'rid' => $deo_rid))->execute();
  $x = um_user("zzqmap{$tag}x");
  $GLOBALS['user'] = (object) array('uid' => $x, 'name' => "zzqmap{$tag}x",
    'roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user', $admin_rid => 'administrator'));
  drupal_static_reset('user_access');
  t_ok(user_access('administer manageapp'), 'the made-up administrator has administrator access');
  try {
    $html = dh_manage_users();
    t_ok(TRUE, 'Users page, administrator with no centre: opens without a database error');
    t_ok(strpos($html, "zzqmap{$tag}a") !== FALSE && strpos($html, "zzqmap{$tag}b") !== FALSE, 'Users page, administrator: lists centre users of any centre');
    t_ok(strpos($html, "zzqmap{$tag}d") === FALSE && strpos($html, "zzqmap{$tag}e") === FALSE, 'Users page, administrator: not users without live centre access');
    t_eq(um_warnings(), '', 'Users page, administrator: no warning');
    preg_match('#<tr[^>]*>(?:(?!</tr>).)*zzqmap' . $tag . 'b(?:(?!</tr>).)*</tr>#s', $html, $m);
    t_eq(isset($m[0]) ? substr_count($m[0], 'Data Entry Operator') : -1, 1, 'Users page: a user at 2 centres shows each role once');
  } catch (Throwable $ex) {
    t_ok(FALSE, 'Users page, administrator with no centre: opens without a database error (got: ' . substr($ex->getMessage(), 0, 80) . ')');
  }
  dh_manage_usermapping();
  t_eq(um_warnings(), '', 'User Mapping page, administrator with no centre: no warning');

  // The new scope gives the same centres and users as the old queries, for real local users with centre access.
  if ($have_scope) {
    $diff = 0; $checked = 0;
    foreach (db_query("select distinct uc_user from dh_user_center where uc_deleted = 0 order by uc_user limit 300")->fetchCol() as $uid) {
      $oc = db_query("select uc_center from dh_user_center where uc_user='" . $uid . "' and uc_deleted=0")->fetchCol();
      $ou = db_query("select uc_user from dh_user_center where uc_center in (" . implode(",", $oc) . ") and uc_deleted=0")->fetchCol();
      foreach (db_query("select u.uid from users u left join user_created_by_data uc on (u.uid=uc.uid) where uc.creator_uid='" . $uid . "'")->fetchCol() as $x)
        if (!in_array($x, $ou)) $ou[] = $x;
      list($nc, $nu) = dh_usermapping_scope($uid);
      if (um_sorted($oc) != um_sorted($nc) || um_sorted($ou) != um_sorted($nu)) $diff++;
      $checked++;
    }
    t_ok($checked > 0, "compared $checked real local users");
    t_eq($diff, 0, 'scope = old queries for every compared user');
  }
});

t_done();
