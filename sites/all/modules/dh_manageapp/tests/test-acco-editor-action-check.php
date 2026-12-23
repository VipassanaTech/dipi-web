<?php
// Accommodation table in Centre Settings (centre/%centre_id/acco-handler), owner 23 Dec 2026. Its page-level check made
// sure every EDITED row belongs to this centre, but only when the action was exactly "edit". A made-up action word
// passed that check, skipped every field check in the Editor library, and was still saved as an edit by row id - so
// another centre's room row could be moved into this centre (the page forces its own centre into csa_center), marked
// deleted or renamed. Now only create / edit / remove (remove is cancelled anyway) are accepted.
//
// The Editor library uses its own database connection, so this test cannot hide its rows in a rolled-back transaction:
// it makes committed made-up rows (centres named "Zzqtest AccoEditor") and deletes them at the end.
// Each request runs in its own process (tool-editor-request.php). Run from the Drupal root:
//   php7.4 sites/all/modules/dh_manageapp/tests/test-acco-editor-action-check.php
require __DIR__ . '/lib.php';

$php = PHP_BINARY;
$tool = __DIR__ . '/tool-editor-request.php';
$tmp = tempnam(sys_get_temp_dir(), 'dhae');

function ae_cleanup() {
  $centres = db_query("select c_id from dh_center where c_name like 'Zzqtest AccoEditor %'")->fetchCol();
  if (!$centres) return;
  db_delete('dh_center_log')->condition('cl_center', $centres, 'IN')->execute();
  db_delete('dh_center_setting_acco')->condition('csa_center', $centres, 'IN')->execute();
  db_delete('dh_center')->condition('c_id', $centres, 'IN')->execute();
}
// One request to the handler of $centre, in its own process. Returns the JSON answer.
function ae_req($centre, $post) {
  global $php, $tool, $tmp;
  file_put_contents($tmp, json_encode($post));
  $out = shell_exec(escapeshellarg($php) . ' ' . escapeshellarg($tool) . ' ' . escapeshellarg("centre/$centre/acco-handler") . ' 1 ' . escapeshellarg($tmp) . ' 2>&1');
  $json = NULL;
  if (($p = strpos($out, '@@JSON@@')) !== FALSE) $json = json_decode(substr($out, $p + 8), TRUE);
  return is_array($json) ? $json : array('unparsed' => substr($out, 0, 300));
}
function ae_refused($json) { return !empty($json['error']) || !empty($json['fieldErrors']) || !empty($json['tool_error']); }
function ae_row($id) { return db_query("select * from dh_center_setting_acco where csa_id = :i", array(':i' => $id))->fetchAssoc(); }
function ae_make($centre, $section, $room) {
  return (int) db_insert('dh_center_setting_acco')->fields(array('csa_center' => $centre, 'csa_gender' => 'M', 'csa_section' => $section,
    'csa_room' => $room, 'csa_deleted' => 0))->execute();
}
function ae_edit($id, $vals, $action = 'edit') {
  return array('action' => $action, 'data' => array("row_$id" => array('dh_center_setting_acco' => $vals)));
}

ae_cleanup(); // leftovers of an earlier crashed run of this test only
try {
  $A = t_make_centre(); $B = t_make_centre();
  db_update('dh_center')->fields(array('c_name' => "Zzqtest AccoEditor A $A"))->condition('c_id', $A)->execute();
  db_update('dh_center')->fields(array('c_name' => "Zzqtest AccoEditor B $B"))->condition('c_id', $B)->execute();
  $a1 = ae_make($A, 'ZA', '1, 2');
  $b1 = ae_make($B, 'ZB', '7, 8');
  $full = function ($section, $room, $deleted = 0) { return array('csa_gender' => 'M', 'csa_section' => $section, 'csa_room' => $room, 'csa_deleted' => $deleted); };

  // The list: centre A shows its own row only (as before).
  $j = ae_req($A, array());
  $ids = array_column((array) @$j['data'], 'DT_RowId');
  t_ok(in_array("row_$a1", $ids) && !in_array("row_$b1", $ids), 'list shows only rows of this centre (as before)');

  // 1. Normal edit of its own row.
  $j = ae_req($A, ae_edit($a1, $full('ZA', '1, 2, 3')));
  t_ok(!ae_refused($j) && ae_row($a1)['csa_room'] === '1, 2, 3', 'own row: edit is saved');

  // 2. Normal "edit" of another centre's row: refused (this check already existed).
  $j = ae_req($A, ae_edit($b1, $full('ZB', 'moved')));
  $r = ae_row($b1);
  t_ok(ae_refused($j) && (int) $r['csa_center'] === $B && $r['csa_room'] === '7, 8', "another centre's row with edit: refused, unchanged");

  // 3. Made-up action on another centre's row: must be refused too.
  $j = ae_req($A, ae_edit($b1, $full('ZB', 'moved 2'), 'editx'));
  $r = ae_row($b1);
  t_ok(ae_refused($j), "made-up action, other centre's row: refused");
  t_ok((int) $r['csa_center'] === $B && $r['csa_room'] === '7, 8', "made-up action, other centre's row: not moved, not changed");

  // 4. Made-up action deleting another centre's row.
  $j = ae_req($A, ae_edit($b1, array('csa_deleted' => 1), 'editx'));
  t_ok(ae_refused($j) && (int) ae_row($b1)['csa_deleted'] === 0, "made-up action cannot delete another centre's row");

  // 5. Made-up action on its own row with an empty room (the field checks would refuse it).
  $j = ae_req($A, ae_edit($a1, $full('ZA', ''), 'update'));
  t_ok(ae_refused($j) && ae_row($a1)['csa_room'] === '1, 2, 3', 'made-up action, own row: refused, unchanged');

  // 6. Made-up action with a row id that does not exist: nothing is added.
  $before = (int) db_query("select count(*) from dh_center_setting_acco where csa_center = :a", array(':a' => $A))->fetchField();
  $j = ae_req($A, ae_edit(999999999, $full('ZA', 'new by id'), 'editx'));
  $after = (int) db_query("select count(*) from dh_center_setting_acco where csa_center = :a", array(':a' => $A))->fetchField();
  t_ok(ae_refused($j) && $after === $before, 'made-up action with an unknown id: refused, nothing added');

  // 7. Create still works and lands in this centre.
  $j = ae_req($A, array('action' => 'create', 'data' => array('0' => array('dh_center_setting_acco' => $full('ZC', '9')))));
  $c = db_query("select csa_center from dh_center_setting_acco where csa_section = 'ZC' and csa_center in (:c)", array(':c' => array($A, $B)))->fetchCol();
  t_ok(!ae_refused($j) && count($c) === 1 && (int) $c[0] === $A, 'create: saved in this centre');

  // 8. Delete button (an edit that sets csa_deleted) on its own row still works.
  $j = ae_req($A, ae_edit($a1, $full('ZA', '1, 2, 3', 1)));
  t_ok(!ae_refused($j) && (int) ae_row($a1)['csa_deleted'] === 1, 'own row: Delete button still works');

  // 9. Remove stays a no-op.
  $j = ae_req($A, array('action' => 'remove', 'data' => array("row_$b1" => array('dh_center_setting_acco' => $full('ZB', '7, 8')))));
  t_ok(ae_row($b1) !== FALSE && (int) ae_row($b1)['csa_deleted'] === 0, 'remove: row kept (as before)');
} catch (Throwable $e) {
  t_ok(FALSE, 'unexpected error: ' . $e->getMessage());
}
ae_cleanup();
@unlink($tmp);
t_eq((int) db_query("select count(*) from dh_center where c_name like 'Zzqtest AccoEditor %'")->fetchField(), 0, 'nothing left behind');
t_done();
