<?php
// User Mapping table (user-mapping/handler), owner 23 Dec 2026. For users without "administer manageapp" the page-level
// check made sure every EDITED row is a mapping of one of the user's own centres, but only when the action was exactly
// "edit". A made-up action word passed that check, skipped the user / centre field checks in the Editor library, and was
// still saved as an edit by row id - so any mapping row (of any centre) could be rewritten to give any user access to
// any centre. Now only create / edit / remove (remove is cancelled anyway) are accepted, for everyone.
//
// The Editor library uses its own database connection, so this test cannot hide its rows in a rolled-back transaction:
// it makes committed made-up centres ("Zzqtest UserMapping ...") and users ("zzq-um-...") and deletes them at the end.
// Each request runs in its own process (tool-editor-request.php). Run from the Drupal root:
//   php7.4 sites/all/modules/dh_manageapp/tests/test-usermapping-editor-action-check.php
require __DIR__ . '/lib.php';

$php = PHP_BINARY;
$tool = __DIR__ . '/tool-editor-request.php';
$tmp = tempnam(sys_get_temp_dir(), 'dhum');

function um_cleanup() {
  $centres = db_query("select c_id from dh_center where c_name like 'Zzqtest UserMapping %'")->fetchCol();
  $users = db_query("select uid from users where name like 'zzq-um-%'")->fetchCol();
  if ($centres) {
    db_delete('dh_center_log')->condition('cl_center', $centres, 'IN')->execute();
    db_delete('dh_user_center')->condition('uc_center', $centres, 'IN')->execute();
    db_delete('dh_center')->condition('c_id', $centres, 'IN')->execute();
  }
  if ($users) {
    db_delete('dh_user_center')->condition('uc_user', $users, 'IN')->execute();
    user_delete_multiple($users);
  }
}
function um_user($tag) {
  $rid = db_query("select rid from role where name = 'Centre Admin'")->fetchField();
  $u = user_save(drupal_anonymous_user(), array('name' => 'zzq-um-' . $tag . '-' . mt_rand(10000, 99999), 'mail' => 'zzq-um@example.invalid',
    'status' => 1, 'roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user', $rid => 'Centre Admin')));
  return (int) $u->uid;
}
function um_map($uid, $centre) {
  return (int) db_insert('dh_user_center')->fields(array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => 0, 'uc_created_by' => 1,
    'uc_updated_by' => 1, 'uc_created' => date('Y-m-d H:i:s'), 'uc_updated' => date('Y-m-d H:i:s')))->execute();
}
function um_row($id) { return db_query("select * from dh_user_center where uc_id = :i", array(':i' => $id))->fetchAssoc(); }
function um_count($uid, $centre) {
  return (int) db_query("select count(*) from dh_user_center where uc_user = :u and uc_center = :c and uc_deleted = 0", array(':u' => $uid, ':c' => $centre))->fetchField();
}
// One request to the handler as $uid, in its own process. Returns the JSON answer.
function um_req($uid, $post) {
  global $php, $tool, $tmp;
  file_put_contents($tmp, json_encode($post));
  $out = shell_exec(escapeshellarg($php) . ' ' . escapeshellarg($tool) . ' user-mapping/handler ' . (int) $uid . ' ' . escapeshellarg($tmp) . ' 2>&1');
  $json = NULL;
  if (($p = strpos($out, '@@JSON@@')) !== FALSE) $json = json_decode(substr($out, $p + 8), TRUE);
  return is_array($json) ? $json : array('unparsed' => substr($out, 0, 300));
}
function um_refused($json) { return !empty($json['error']) || !empty($json['fieldErrors']) || !empty($json['tool_error']) || !empty($json['unparsed']); }
function um_post($id, $vals, $action = 'edit') {
  return array('action' => $action, 'data' => array("row_$id" => array('dh_user_center' => $vals)));
}
function um_vals($uid, $centre, $deleted = 0) { return array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => $deleted); }

um_cleanup(); // leftovers of an earlier crashed run of this test only
try {
  $A = t_make_centre(); $A2 = t_make_centre(); $B = t_make_centre();
  foreach (array('A' => $A, 'A2' => $A2, 'B' => $B) as $n => $c)
    db_update('dh_center')->fields(array('c_name' => "Zzqtest UserMapping $n $c"))->condition('c_id', $c)->execute();
  $U = um_user('u'); $V = um_user('v'); $W = um_user('w');
  um_map($U, $A); um_map($U, $A2);   // U: the Centre Admin making the requests (centres A and A2)
  $mV = um_map($V, $A);              // V: a user of centre A
  $mW = um_map($W, $B);              // W: a user of another centre B
  $GLOBALS['user'] = user_load($U, TRUE); drupal_static_reset('user_access');
  t_ok(!user_access('administer manageapp'), '(test user is not an administrator)');

  // The list: U sees mappings of its own centres only (as before).
  $j = um_req($U, array());
  $ids = array_column((array) @$j['data'], 'DT_RowId');
  t_ok(in_array("row_$mV", $ids) && !in_array("row_$mW", $ids), 'list shows only mappings of own centres (as before)');

  // 1. Normal "edit" of another centre's mapping: refused (this check already existed).
  $j = um_req($U, um_post($mW, um_vals($U, $B)));
  $r = um_row($mW);
  t_ok(um_refused($j) && (int) $r['uc_user'] === $W && (int) $r['uc_center'] === $B, "another centre's mapping with edit: refused, unchanged");

  // 2. Made-up action on another centre's mapping, giving U access to centre B: must be refused.
  $j = um_req($U, um_post($mW, um_vals($U, $B), 'editx'));
  $r = um_row($mW);
  t_ok(um_refused($j), "made-up action, other centre's mapping: refused");
  t_ok((int) $r['uc_user'] === $W && (int) $r['uc_center'] === $B && um_count($U, $B) === 0, "made-up action: U did not get access to centre B");

  // 3. Made-up action on its own centre's mapping, moving V to centre B (the field checks would refuse it).
  $j = um_req($U, um_post($mV, um_vals($V, $B), 'update'));
  $r = um_row($mV);
  t_ok(um_refused($j) && (int) $r['uc_center'] === $A, "made-up action, own mapping moved to another centre: refused, unchanged");

  // 4. Made-up action deleting another centre's mapping.
  $j = um_req($U, um_post($mW, array('uc_deleted' => 1), 'editx'));
  t_ok(um_refused($j) && (int) um_row($mW)['uc_deleted'] === 0, "made-up action cannot delete another centre's mapping");

  // 5. Made-up action with a row id that does not exist: nothing is added.
  $before = (int) db_query("select count(*) from dh_user_center where uc_user = :u", array(':u' => $U))->fetchField();
  $j = um_req($U, um_post(999999999, um_vals($U, $B), 'editx'));
  $after = (int) db_query("select count(*) from dh_user_center where uc_user = :u", array(':u' => $U))->fetchField();
  t_ok(um_refused($j) && $after === $before && um_count($U, $B) === 0, 'made-up action with an unknown id: refused, nothing added');

  // 6. Create still works for a user and centre of its own, and is refused for another centre (as before).
  $j = um_req($U, array('action' => 'create', 'data' => array('0' => array('dh_user_center' => um_vals($V, $A2)))));
  t_ok(!um_refused($j) && um_count($V, $A2) === 1, 'create: own user to own centre is saved');
  $j = um_req($U, array('action' => 'create', 'data' => array('0' => array('dh_user_center' => um_vals($U, $B)))));
  t_ok(um_refused($j) && um_count($U, $B) === 0, 'create: access to another centre refused (as before)');

  // 7. Delete button (an edit that sets uc_deleted) on its own centre's mapping still works.
  $j = um_req($U, um_post($mV, um_vals($V, $A, 1)));
  t_ok(!um_refused($j) && (int) um_row($mV)['uc_deleted'] === 1, 'own mapping: Delete button still works');

  // 8. Remove stays a no-op.
  $j = um_req($U, array('action' => 'remove', 'data' => array("row_$mW" => array('dh_user_center' => um_vals($W, $B)))));
  t_ok(um_row($mW) !== FALSE && (int) um_row($mW)['uc_deleted'] === 0, 'remove: mapping kept (as before)');

  // 9. Administrators: a made-up action is refused too; a normal edit still works.
  $j = um_req(1, um_post($mW, um_vals($W, $A), 'editx'));
  t_ok(um_refused($j) && (int) um_row($mW)['uc_center'] === $B, 'administrator: made-up action refused');
  $j = um_req(1, um_post($mW, um_vals($W, $A2)));
  t_ok(!um_refused($j) && (int) um_row($mW)['uc_center'] === $A2, 'administrator: normal edit still saved');
} catch (Throwable $e) {
  t_ok(FALSE, 'unexpected error: ' . $e->getMessage());
}
$GLOBALS['user'] = drupal_anonymous_user();
um_cleanup();
@unlink($tmp);
t_eq((int) db_query("select count(*) from dh_center where c_name like 'Zzqtest UserMapping %'")->fetchField()
  + (int) db_query("select count(*) from users where name like 'zzq-um-%'")->fetchField(), 0, 'nothing left behind');
t_done();
