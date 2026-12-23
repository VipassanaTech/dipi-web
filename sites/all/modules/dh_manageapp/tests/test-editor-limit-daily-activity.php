<?php
// Table pages (DataTables Editor) and Daily Activity (owner, 23 Dec 2026).
// 1. The Editor tables (Manage Courses, Accommodation, Letter Fields, User Mapping) send "start at row X, show Y rows"
//    from the browser. Those two values were pasted into the database question as text, and the Editor's own database
//    connection allowed several commands at once, so "10; <any command>" ran. Now both are whole numbers, and the
//    connection runs one command per call (like Drupal's own).
// 2. Daily Activity took the dates from the raw request and pasted them, and the course / event / user values, into
//    the database question. Now only the checked values are used, every value is passed separately, the range is
//    limited (31 days by default, at most 10,000 rows) and names / messages are shown as text, not HTML.
// The Editor checks only use harmless session variables on the Editor's own connection (nothing is written).
// Daily Activity uses made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-editor-limit-daily-activity.php
// (DH_EDITOR_PHP=<folder> points the Editor part at another copy of the library, to see the old code fail.)
require __DIR__ . '/lib.php';

$editor_php = getenv('DH_EDITOR_PHP') ?: 'sites/all/libraries/editor/php';
include_once $editor_php . '/DataTables.php';   // gives $db: the Editor's own database connection
use DataTables\Editor, DataTables\Editor\Field;

echo "Editor connection\n";
$flag = function ($name) use ($db) { $r = $db->sql("select @$name as v")->fetch(); return $r["v"]; };
$err = '';
try { $db->sql("select 1; set @dh_t_one = 7"); } catch (Exception $e) { $err = $e->getMessage(); }
t_ok($err !== '', 'two commands in one call are refused');
t_eq($flag('dh_t_one'), NULL, 'the second command did not run');

echo "Query LIMIT / OFFSET\n";
$rows = $db->query('select')->table('dh_type_detail')->get('td_id')->limit("1; set @dh_t_two = 9")->exec()->fetchAll();
t_eq(count($rows), 1, 'text after the number is dropped: LIMIT 1');
t_eq($flag('dh_t_two'), NULL, 'command after LIMIT did not run');
$rows = $db->query('select')->table('dh_type_detail')->get('td_id')->limit(2)->offset("1; set @dh_t_two_b = 3")->exec()->fetchAll();
t_eq(count($rows), 2, 'text after the offset number is dropped');
t_eq($flag('dh_t_two_b'), NULL, 'command after OFFSET did not run');

echo "Editor table read (the overnight request)\n";
$total = (int) db_query("select count(*) from dh_type_detail")->fetchField();
$read = function ($start, $length) use ($db) {
  $col = array('searchable' => 'true', 'orderable' => 'true', 'search' => array('value' => '', 'regex' => 'false'));
  return Editor::inst($db, 'dh_type_detail', 'td_id')
    ->fields(Field::inst('td_id'), Field::inst('td_key'))
    ->process(array('draw' => '1', 'start' => $start, 'length' => $length,
      'columns' => array(array('data' => 'td_id') + $col, array('data' => 'td_key') + $col),
      'order' => array(array('column' => '0', 'dir' => 'asc')), 'search' => array('value' => '', 'regex' => 'false')))
    ->data();
};
$out = $read('0', "2; set @dh_t_three = 5");
t_ok(empty($out['error']), 'request with a command in length gives no database error');
t_eq(count($out['data']), 2, 'only 2 rows come back');
t_eq($flag('dh_t_three'), NULL, 'command in length did not run');
$out = $read("1; set @dh_t_four = 5", '3');
t_ok(empty($out['error']), 'request with a command in start gives no database error');
t_eq(count($out['data']), 3, 'start text is read as the number 1: 3 rows');
t_eq($flag('dh_t_four'), NULL, 'command in start did not run');
$out = $read('0', '-1');
t_eq(count($out['data']), $total, 'length -1 still means "show all"');
$out = $read('2', '2');
$first = $read('0', '4');
t_eq(array_column($out['data'], 'td_id'), array_slice(array_column($first['data'], 'td_id'), 2, 2), 'paging still works: rows 3-4');

echo "The four table pages use this library\n";
$m = drupal_get_path('module', 'dh_manageapp');
foreach (array("$m/dh_manageapp.module", "$m/inc/centre.inc", "$m/inc/course.inc", "$m/inc/letters.inc") as $f)
  t_ok(strpos(file_get_contents($f), 'include_once "sites/all/libraries/editor/php/DataTables.php"') !== FALSE, basename($f) . ' loads the fixed library');

echo "Daily Activity: dates\n";
t_eq(dh_activity_date('2026-12-01'), '2026-12-01', 'plain date kept');
t_eq(dh_activity_date('2026-12-01 00:00:00'), '2026-12-01', 'date with time: date part');
t_eq(dh_activity_date(array('date' => '2026-12-01')), '2026-12-01', 'date in an array');
t_eq(dh_activity_date("x' union select 1 -- "), '', 'text is not a date');
t_eq(dh_activity_date('2026-02-30'), '', '30 February is not a date');
t_eq(dh_activity_date(''), '', 'empty is not a date');

echo "Daily Activity: submit keeps only the checked values\n";
$fs = array('input' => array('date_start' => "2026-12-01' union select pass from users -- ", 'user' => "1' or '1'='1"),
  'values' => array('date_start' => '2026-12-01 00:00:00', 'date_end' => '2026-12-31 00:00:00', 'event' => '', 'course' => '', 'user' => ''));
$form = array();
dh_daily_activity_form_submit($form, $fs);
t_eq($fs['storage']['date_start'], '2026-12-01 00:00:00', 'start date comes from the checked value, not the raw request');
t_eq($fs['storage']['user'], '', 'user comes from the checked value');
t_ok($fs['rebuild'] === TRUE, 'form is rebuilt to show the results');

echo "Daily Activity: search\n";
t_in_txn(function () {
  $centre = t_make_centre();
  $course = t_make_course(array('c_center' => $centre, 'c_name' => 'Zzqtest Daily Activity'));
  $app = t_make_applicant($course, array('a_center' => $centre, 'a_f_name' => '<b>Zzqbold</b>', 'a_l_name' => 'Zzqtest'));
  $log = function ($when, $event, $msg) use ($centre, $app) {
    db_insert('dh_log')->fields(array('l_center' => $centre, 'l_module' => 'Applicant', 'l_identifier' => $app,
      'l_event' => $event, 'l_msg' => $msg, 'l_tstamp' => $when, 'l_user' => 0))->execute();
  };
  $log('2026-11-30 23:59:59', 'Letter', 'zzq before range');
  $log('2026-12-01 00:00:00', 'Letter', 'zzq first second <script>alert(1)</script> Zzq Name <zzq@example.invalid>');
  $log('2026-12-31 23:59:59', 'Status Change', 'zzq last second');
  $log('2027-01-01 00:00:00', 'Letter', 'zzq after range');

  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', '', '', '');
  t_ok(strpos($out, 'zzq first second') !== FALSE && strpos($out, 'zzq last second') !== FALSE, 'whole first and last day are included');
  t_ok(strpos($out, 'zzq before range') === FALSE && strpos($out, 'zzq after range') === FALSE, 'days outside the range are left out');
  t_ok(strpos($out, '<script>') === FALSE && strpos($out, '&lt;script&gt;') !== FALSE, 'a script in a message is shown as text');
  t_ok(strpos($out, '&lt;zzq@example.invalid&gt;') !== FALSE, 'an address in <...> is now visible as text');
  t_ok(strpos($out, '<b>Zzqbold') === FALSE && strpos($out, '&lt;b&gt;Zzqbold') !== FALSE, 'applicant name is shown as text');

  $out = dh_activity_search_results($centre, '2026-12-31', '2026-12-01', '', '', '');
  t_ok(strpos($out, 'zzq last second') !== FALSE, 'start and end typed the wrong way round still work');
  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', 'Status Change', '', '');
  t_ok(strpos($out, 'zzq last second') !== FALSE && strpos($out, 'zzq first second') === FALSE, 'event filter works');
  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', '', $course, '');
  t_ok(strpos($out, 'zzq first second') !== FALSE, 'course filter works');

  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', '', '', "1' or '1'='1");
  t_eq($out, '', 'a quote in the user value finds nothing and breaks nothing');
  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', "x' union select name, pass, 1, 1, 1, 1 from users -- ", '', '');
  t_eq($out, '', 'a command in the event value finds nothing and breaks nothing');
  $out = dh_activity_search_results($centre, "2026-12-01' union select 1 -- ", '2026-12-31', '', '', '');
  t_ok(strpos($out, 'zzq first second') !== FALSE && strpos($out, 'union') === FALSE, 'only the 10 date characters of the start date are used');

  $out = dh_activity_search_results($centre, '2026-01-01', '2026-12-31', '', '', '');
  t_ok(strpos($out, '31 days or less') !== FALSE, 'a whole year is refused (31 days at most)');
  $out = dh_activity_search_results($centre, '2026-12-01', 'not a date', '', '', '');
  t_ok(strpos($out, 'valid start date and end date') !== FALSE, 'a bad end date gives a message');

  $GLOBALS['conf']['dh_daily_activity_max_rows'] = 1;
  $out = dh_activity_search_results($centre, '2026-12-01', '2026-12-31', '', '', '');
  unset($GLOBALS['conf']['dh_daily_activity_max_rows']);
  t_ok(strpos($out, 'zzq last second') !== FALSE && strpos($out, 'zzq first second') === FALSE, 'row cap keeps the newest rows');
  t_ok(strpos($out, 'Showing the latest 1 entries') !== FALSE, 'row cap says so');
});

t_done();
