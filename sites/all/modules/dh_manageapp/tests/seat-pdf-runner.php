<?php
// Makes ONE seating page or seating section PDF for the seat-grid tests (test-seat-pdf-row-wrap.php,
// test-seat-page-zoom.php), in its own PHP process (the PDF page prints the PDF and then exits). A made-up course
// is set up inside a transaction that is ALWAYS rolled back, then the page HTML or the PDF bytes are printed.
// Local only. Usage, from the Drupal root:
//   php7.4 sites/all/modules/dh_manageapp/tests/seat-pdf-runner.php '{"sheets":1}'
// Input (JSON):
//   page:   "main" | "group" | "at" = print that page's HTML (main plan, group plan, the AT Portal's read-only plan);
//           left out = make a section PDF.
//   sec:    section of the PDF (default "g1_M"); plan: "group" (default) or "main"; sheets: 1 (one A4), 2 or 4.
// The made-up course: Male 12 seats wide, 10 rows deep (front row full, each person named after their seat,
// NxA1 ...; one person at the back); Female 8 seats wide, 4 rows deep (front row full, one at the back). Same seats
// in the main plan and in Group 1. The plan's CSS is fetched from http://dipi.localhost, as the page does.
if (php_sapi_name() !== 'cli') { exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'dipi.localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
if (stripos(db_query("select @@hostname")->fetchField(), 'vri') !== FALSE) { echo "Refusing: local only.\n"; exit(1); }
error_reporting(E_ERROR | E_PARSE);   // no notices in the page or the PDF bytes
$in = json_decode(isset($argv[1]) ? $argv[1] : '', TRUE);
$page = (isset($in['page']) && in_array($in['page'], array('main', 'group', 'at'), TRUE)) ? $in['page'] : '';
$sheets = (isset($in['sheets']) && in_array((int) $in['sheets'], array(2, 4), TRUE)) ? (string) (int) $in['sheets'] : '';
$sec = (isset($in['sec']) && preg_match('/^[A-Za-z0-9_]+$/', $in['sec'])) ? $in['sec'] : 'g1_M';
$plan = (isset($in['plan']) && $in['plan'] === 'main') ? 'main' : 'group';
$GLOBALS['user'] = user_load(1);
$GLOBALS['sp_txn'] = db_transaction();
// The page prints and exits: take the output out of the buffers, undo every change, then print it.
ob_start();
register_shutdown_function(function () {
  $out = '';
  while (ob_get_level() > 0) { $out = ob_get_clean() . $out; }
  $GLOBALS['sp_txn']->rollback();
  echo $out;
});

// A centre with seat settings; for this run only (rolled back): Male side 12 seats wide, Female 8, labels A1 B1 ...
$centre = (int) db_query("select cs_center from dh_center_setting where cs_center > 0 order by cs_center limit 1")->fetchField();
$cfg = "[RIGHT]\ngender = M\nSeatsPerRow = 12\nSeatsPerRowChowky = 1\nSeatDirection = left\n\n[LEFT]\ngender = F\nSeatsPerRow = 8\nSeatsPerRowChowky = 1\nSeatDirection = left\n";
db_update('dh_center_setting')->fields(array('cs_seat_config' => $cfg, 'cs_seat_naming_conv' => 1))->condition('cs_center', $centre)->execute();
db_update('dh_center_hall')->fields(array('ch_deleted' => 1))->condition('ch_center', $centre)->execute();   // no hall names in the title
dh_halls_reset();

// A made-up course at that centre (copied from the newest course row).
$c = db_query("select * from dh_course where c_center > 0 order by c_id desc limit 1")->fetchAssoc();
unset($c['c_id']);
$c = array_merge($c, array('c_center' => $centre, 'c_name' => 'TEST seat pdf', 'c_combined_seat_course' => 0, 'c_deleted' => 0, 'c_cancelled' => 0));
$course = (int) db_insert('dh_course')->fields($c)->execute();

// [gender, row, col]: the front row full, each person named after the seat they sit on, and one at the back.
$seats = array();
for ($col = 0; $col < 12; $col++) $seats[] = array('M', 0, $col);
$seats[] = array('M', 9, 11);
for ($col = 0; $col < 8; $col++) $seats[] = array('F', 0, $col);
$seats[] = array('F', 3, 7);
$cols = db_query("desc dh_applicant")->fetchCol();
foreach ($seats as $s) {
  list($g, $row, $col) = $s;
  $a = array('a_center' => $centre, 'a_course' => $course, 'a_type' => 'Student', 'a_gender' => $g, 'a_old' => 0, 'a_attended' => 1,
    'a_status' => 'Confirmed', 'a_f_name' => 'Nx' . dh_seat_label($col, $row, 1), 'a_l_name' => '', 'a_dob' => '1980-01-01',
    'a_email' => '', 'a_phone_mobile' => '', 'a_photo' => '', 'a_uri' => '', 'a_aadhar' => '', 'a_pancard' => '', 'a_voter_id' => '',
    'a_passport' => '', 'a_created_by' => 0, 'a_updated_by' => 0);
  $id = (int) db_insert('dh_applicant')->fields(array_intersect_key($a, array_flip($cols)))->execute();
  db_insert('dh_applicant_attended')->fields(array('aa_applicant' => $id, 'aa_created_by' => 0, 'aa_updated_by' => 0, 'aa_group' => 1,
    'aa_chowky' => 0, 'aa_chair' => 0, 'aa_backrest' => 0, 'aa_seat_row' => $row, 'aa_seat_col' => $col,
    'aa_group_seat_row' => $row, 'aa_group_seat_col' => $col))->execute();
}

if ($page === 'main') { $_GET['q'] = "seating/$centre/$course"; echo dh_generate_seating_plan($centre, array($course), '', FALSE, TRUE); exit; }
if ($page === 'at') { $_GET['q'] = "seating/$centre/$course"; echo dh_generate_seating_plan($centre, array($course), '', TRUE, TRUE); exit; }
if ($page === 'group') { $_GET['q'] = "group-seating/$centre/$course"; echo dh_generate_group_seating_plan($centre, array($course), '', TRUE); exit; }

$_GET['q'] = "seating-section-pdf/$centre/$course";
$_REQUEST = array('sec' => $sec, 'plan' => $plan);
if ($sheets) $_REQUEST['sheets'] = $sheets;
dh_seating_section_pdf();   // prints the PDF and exits
exit;
