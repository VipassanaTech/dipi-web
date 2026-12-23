<?php
// Manage Courses table (course/handler/%centre_id), owner 23 Dec 2026. The table checked the centre only when LISTING
// courses. On save it took any course id the browser sent, so a Centre Admin could change, move (the page forces its own
// centre into c_center), delete or un-finalize another centre's course; a made-up "action" word also skipped every field
// check. And when the End Date was empty, the posted course type was pasted into a query.
// Now: only create / edit / remove (remove is cancelled anyway) are accepted; every edited course must be an open
// (not deleted, not finalized) course of this centre; the course type goes to the query as a whole number.
//
// The Editor library uses its own database connection, so this test cannot hide its rows in a rolled-back transaction:
// it makes committed made-up rows (centres named "Zzqtest CourseEditor") and deletes them at the end.
// Each request runs in its own process (tool-editor-request.php). Run from the Drupal root:
//   php7.4 sites/all/modules/dh_manageapp/tests/test-course-editor-centre-check.php
require __DIR__ . '/lib.php';

$php = PHP_BINARY;
$tool = __DIR__ . '/tool-editor-request.php';
$tmp = tempnam(sys_get_temp_dir(), 'dhce');

function ce_cleanup() {
  $centres = db_query("select c_id from dh_center where c_name like 'Zzqtest CourseEditor %'")->fetchCol();
  if (!$centres) return;
  $courses = db_query("select c_id from dh_course where c_center in (:c)", array(':c' => $centres))->fetchCol();
  if ($courses) {
    db_delete('dh_course_log')->condition('crl_course', $courses, 'IN')->execute();
    db_delete('dh_log')->condition('l_module', array('Course', 'Course-Edit'), 'IN')->condition('l_identifier', $courses, 'IN')->execute();
    db_delete('dh_course')->condition('c_id', $courses, 'IN')->execute();
  }
  db_delete('dh_center')->condition('c_id', $centres, 'IN')->execute();
}

// One request to the handler of $centre, in its own process. Returns array(json answer, @variable value or NULL).
function ce_req($centre, $post, $var = '') {
  global $php, $tool, $tmp;
  file_put_contents($tmp, json_encode($post));
  $out = shell_exec(escapeshellarg($php) . ' ' . escapeshellarg($tool) . ' ' . escapeshellarg("course/handler/$centre") . ' 1 '
    . escapeshellarg($tmp) . ($var !== '' ? ' ' . escapeshellarg($var) : '') . ' 2>&1');
  $json = NULL; $val = NULL;
  if (($p = strpos($out, '@@JSON@@')) !== FALSE) {
    $rest = substr($out, $p + 8);
    $q = strpos($rest, "\n@@VAR@@");
    $json = json_decode($q === FALSE ? $rest : substr($rest, 0, $q), TRUE);
    if ($q !== FALSE) $val = trim(substr($rest, $q + 8));
  }
  if (!is_array($json)) $json = array('unparsed' => substr($out, 0, 300));
  return array($json, $val);
}
function ce_refused($json) { return !empty($json['error']) || !empty($json['fieldErrors']) || !empty($json['tool_error']); }
function ce_course($id) { return db_query("select * from dh_course where c_id = :c", array(':c' => $id))->fetchAssoc(); }

ce_cleanup(); // leftovers of an earlier crashed run of this test only
try {
  $A = t_make_centre(); $B = t_make_centre();
  db_update('dh_center')->fields(array('c_name' => "Zzqtest CourseEditor A $A"))->condition('c_id', $A)->execute();
  db_update('dh_center')->fields(array('c_name' => "Zzqtest CourseEditor B $B"))->condition('c_id', $B)->execute();
  $dates = array('c_enrol_date' => date('Y-m-d', strtotime('-100 days')), 'c_comments' => 'Zzqtest original');
  $A1 = t_make_course(array('c_center' => $A) + $dates);
  $A2 = t_make_course(array('c_center' => $A, 'c_finalized' => 1, 'c_finalized_tstamp' => date('Y-m-d H:i:s')) + $dates);
  $B1 = t_make_course(array('c_center' => $B) + $dates);
  $type = ce_course($A1)['c_course_type'];

  // The page's own list: centre A shows A1 only.
  list($j) = ce_req($A, array());
  $ids = array(); $rowA1 = NULL;
  foreach ((array) @$j['data'] as $r) { $ids[] = $r['DT_RowId']; if ($r['DT_RowId'] === "row_$A1") $rowA1 = $r['dh_course']; }
  t_ok(in_array("row_$A1", $ids) && !in_array("row_$A2", $ids) && !in_array("row_$B1", $ids), 'list shows only open courses of this centre (as before)');
  t_ok(is_array($rowA1), 'got the row the page would edit');
  if (!is_array($rowA1)) throw new Exception('no row to edit: ' . json_encode($j));
  unset($rowA1['c_id'], $rowA1['c_reopened']);
  $edit = function ($id, $over, $action = 'edit') use ($rowA1) {
    return array('action' => $action, 'data' => array("row_$id" => array('dh_course' => array_merge($rowA1, $over))));
  };

  // 1. Normal edit of its own course still works.
  list($j) = ce_req($A, $edit($A1, array('c_comments' => 'Zzqtest edited A1')));
  $c = ce_course($A1);
  t_ok(!ce_refused($j) && $c['c_comments'] === 'Zzqtest edited A1' && (int) $c['c_center'] === $A, 'own course: edit is saved');

  // 2. Another centre's course: refused, not moved, not changed.
  list($j) = ce_req($A, $edit($B1, array('c_comments' => 'Zzqtest moved')));
  $c = ce_course($B1);
  t_ok(ce_refused($j), "another centre's course: refused");
  t_ok((int) $c['c_center'] === $B && $c['c_comments'] === 'Zzqtest original', "another centre's course: not moved, not changed");

  // 3. Made-up action on another centre's course.
  list($j) = ce_req($A, $edit($B1, array('c_comments' => 'Zzqtest moved 2', 'c_deleted' => 1), 'editx'));
  $c = ce_course($B1);
  t_ok(ce_refused($j) && (int) $c['c_center'] === $B && (int) $c['c_deleted'] === 0, "made-up action, other centre: refused, unchanged");

  // 4. Made-up action on its own course with an End Date before the Start Date (field checks would refuse it).
  $before = ce_course($A1);
  list($j) = ce_req($A, $edit($A1, array('c_end' => date('d M Y', strtotime($before['c_start'] . ' -5 days'))), 'editx'));
  t_ok(ce_refused($j) && ce_course($A1)['c_end'] === $before['c_end'], 'made-up action, own course: refused, dates unchanged');

  // 5. Its own FINALIZED course (not in the list): cannot be un-finalized from this table.
  list($j) = ce_req($A, $edit($A2, array('c_finalized' => '0', 'c_comments' => 'Zzqtest unfinalized')));
  $c = ce_course($A2);
  t_ok(ce_refused($j) && (int) $c['c_finalized'] === 1 && $c['c_comments'] === 'Zzqtest original', 'own finalized course: refused, still finalized');

  // 6. Course type pasted into a query when the End Date is empty.
  list($j, $v) = ce_req($A, $edit($A1, array('c_end' => '', 'c_course_type' => "$type or td_id=(select @dh_t_ct := 7)")), 'dh_t_ct');
  t_eq($v, 'NULL', 'course type text does not reach the query as SQL');
  t_eq(ce_course($A1)['c_course_type'], $type, 'course type unchanged');

  // 7. Create still works and always lands in this centre.
  list($j) = ce_req($A, array('action' => 'create', 'data' => array('0' => array('dh_course' => array_merge($rowA1, array('c_comments' => 'Zzqtest created'))))));
  $new = db_query("select c_id, c_center from dh_course where c_comments = 'Zzqtest created'")->fetchAll();
  t_ok(!ce_refused($j) && count($new) === 1 && (int) $new[0]->c_center === $A, 'create: saved in this centre');

  // 8. Remove stays a no-op (the page never deletes rows).
  list($j) = ce_req($A, array('action' => 'remove', 'data' => array("row_$A1" => array('dh_course' => $rowA1))));
  $c = ce_course($A1);
  t_ok($c && (int) $c['c_deleted'] === 0, 'remove: row kept (as before)');

  // 9. Reading with no action still works for a centre with no courses.
  list($j) = ce_req($B, array());
  t_ok(isset($j['data']) && count($j['data']) === 1, 'other centre lists its own course');
} catch (Throwable $e) {
  t_ok(FALSE, 'unexpected error: ' . $e->getMessage());
}
ce_cleanup();
@unlink($tmp);
t_eq((int) db_query("select count(*) from dh_center where c_name like 'Zzqtest CourseEditor %'")->fetchField(), 0, 'nothing left behind');
t_done();
