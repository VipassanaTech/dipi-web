<?php
// The search list never shows the word "null" (or "undefined") for an empty box: every row value it sends is
// text, never NULL, and the RecoAT/AreaT line shows its "( status )" only when there is a status.
// Case: an old student on a long course with no old-student section, no long-course row and no extra details
// (as the DhammaReg import made them), and a new student on a 10-day course.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-search-no-null.php
require __DIR__ . '/lib.php';

// The rows the search list sends to the page (the "var dataset = [...]" line), by application id.
function t_search_rows($where, $centre) {
  drupal_static_reset('drupal_add_js');
  dh_manageapp_search_results('applicant', $where, $centre);
  $inline = '';
  foreach (drupal_add_js() as $item) if (isset($item['type']) && $item['type'] == 'inline') $inline .= $item['data'];
  $rows = array();
  if (preg_match('/var dataset = (\[.*?\]);\n/s', $inline, $m))
    foreach ((array) json_decode($m[1], TRUE) as $r) $rows[$r['aid']] = $r;
  return array($rows, $inline);
}
function t_null_keys($row) {
  $out = array();
  foreach ($row as $k => $v) if ($v === NULL) $out[] = $k;
  return $out;
}

t_in_txn(function () {
  $lc_type = db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_val3 = 'LC' order by td_id limit 1")->fetchField();
  $ten_type = db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_val3 = '10-Day' order by td_id limit 1")->fetchField();
  t_ok($lc_type && $ten_type, 'found a long-course type and a 10-day type');
  $lc = t_make_course(array('c_course_type' => $lc_type));
  $ten = t_make_course(array('c_course_type' => $ten_type));
  $centre = (int) db_query("select c_center from dh_course where c_id = :c", array(':c' => $lc))->fetchField();
  db_update('dh_course')->fields(array('c_center' => $centre))->condition('c_id', $ten)->execute();

  $old = t_make_applicant($lc, array('a_old' => 1, 'a_status' => 'Attended', 'a_friend_family_details' => NULL, 'a_department' => NULL, 'a_extra' => NULL));
  $new = t_make_applicant($ten, array('a_old' => 0, 'a_status' => 'Attended'));
  t_eq((int) db_query("select count(*) from dh_applicant_course where ac_applicant = :a", array(':a' => $old))->fetchField(), 0, 'old student has no old-student section');
  t_eq((int) db_query("select count(*) from dh_applicant_lc where al_applicant = :a", array(':a' => $old))->fetchField(), 0, 'old student has no long-course row');

  list($rows, $inline) = t_search_rows("a_id in ($old, $new)", $centre);
  t_ok(isset($rows[$old]) && isset($rows[$new]), 'both applications are in the list');
  $o = isset($rows[$old]) ? $rows[$old] : array();
  $n = isset($rows[$new]) ? $rows[$new] : array();

  t_eq(t_null_keys($o), array(), 'old student row: no value is NULL');
  t_eq(t_null_keys($n), array(), 'new student row: no value is NULL');
  foreach (array('reco_t', 'reco_status', 'area_t', 'area_status', 'first_course', 'last_course', 'practice_details', 'Dept', 'extra', 'friend_family') as $k)
    t_ok(array_key_exists($k, $o) && $o[$k] === '', "old student: $k is blank");
  t_ok(!empty($o['long_course']), 'old student row is marked long course');
  t_ok(array_key_exists('practice_details', $n) && $n['practice_details'] === '', 'new student: practice_details is there and blank (not undefined)');
  t_eq($o['course_10d'], '0', 'course counts still show 0');

  // The RecoAT/AreaT line: "( status )" only when there is a status.
  t_ok(strpos($inline, '" ("+d.reco_status+")</td>') === FALSE && strpos($inline, '" ("+d.area_status+")</td>') === FALSE, 'no bare "(" + status + ")" left');
  t_ok(strpos($inline, '(d.reco_status ? " ("+d.reco_status+")" : "")') !== FALSE, 'RecoAT status in brackets only when there is one');
  t_ok(strpos($inline, '(d.area_status ? " ("+d.area_status+")" : "")') !== FALSE, 'AreaT status in brackets only when there is one');
});
t_done();
