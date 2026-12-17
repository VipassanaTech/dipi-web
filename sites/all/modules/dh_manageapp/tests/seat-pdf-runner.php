<?php
// Makes ONE seating section PDF ("Print this section" / "on 2 sheets") for test-seat-pdf-row-wrap.php, in its own
// PHP process (the PDF page prints the PDF and then exits). A made-up course with a 12-seat-wide Group 1 - Male grid
// is set up inside a transaction that is ALWAYS rolled back, then the PDF bytes are printed. Local only. Usage, from
// the Drupal root:
//   php7.4 sites/all/modules/dh_manageapp/tests/seat-pdf-runner.php '{"sheets":1}'
// sheets: 1 (one A4) or 2 (on 2 sheets). The plan's CSS is fetched from http://dipi.localhost, as the page does.
if (php_sapi_name() !== 'cli') { exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'dipi.localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
if (stripos(db_query("select @@hostname")->fetchField(), 'vri') !== FALSE) { echo "Refusing: local only.\n"; exit(1); }
error_reporting(E_ERROR | E_PARSE);   // no notices in the PDF bytes
$in = json_decode(isset($argv[1]) ? $argv[1] : '', TRUE);
$sheets = (isset($in['sheets']) && (int) $in['sheets'] == 2) ? '2' : '';
$GLOBALS['user'] = user_load(1);
$GLOBALS['sp_txn'] = db_transaction();
// The page prints and exits: take the PDF out of the buffers, undo every change, then print the PDF.
ob_start();
register_shutdown_function(function () {
  $out = '';
  while (ob_get_level() > 0) { $out = ob_get_clean() . $out; }
  $GLOBALS['sp_txn']->rollback();
  echo $out;
});

// A centre with seat settings; for this run only (rolled back) its Male side is 12 seats wide, labels A1 B1 ...
$centre = (int) db_query("select cs_center from dh_center_setting where cs_center > 0 order by cs_center limit 1")->fetchField();
$cfg = "[RIGHT]\ngender = M\nSeatsPerRow = 12\nSeatsPerRowChowky = 1\nSeatDirection = left\n\n[LEFT]\ngender = F\nSeatsPerRow = 6\nSeatsPerRowChowky = 1\nSeatDirection = left\n";
db_update('dh_center_setting')->fields(array('cs_seat_config' => $cfg, 'cs_seat_naming_conv' => 1))->condition('cs_center', $centre)->execute();
db_update('dh_center_hall')->fields(array('ch_deleted' => 1))->condition('ch_center', $centre)->execute();   // no hall names in the title
dh_halls_reset();

// A made-up ended course at that centre (copied from the newest course row).
$c = db_query("select * from dh_course where c_center > 0 order by c_id desc limit 1")->fetchAssoc();
unset($c['c_id']);
$c = array_merge($c, array('c_center' => $centre, 'c_name' => 'TEST seat pdf', 'c_combined_seat_course' => 0, 'c_deleted' => 0, 'c_cancelled' => 0));
$course = (int) db_insert('dh_course')->fields($c)->execute();

// Group 1 - Male: the front row (row 0) full, 12 seats, each person named after the seat they sit on (NxA1 ...),
// and one person at the back (row 9) so the grid is 10 rows deep, like the real Group 3 (2 sheets then shrink it).
$cols = db_query("desc dh_applicant")->fetchCol();
$seats = array();
for ($col = 0; $col < 12; $col++) $seats[] = array(0, $col);
$seats[] = array(9, 11);
foreach ($seats as $i => $rc) {
  $a = array('a_center' => $centre, 'a_course' => $course, 'a_type' => 'Student', 'a_gender' => 'M', 'a_old' => 0, 'a_attended' => 1,
    'a_status' => 'Confirmed', 'a_f_name' => 'Nx' . dh_seat_label($rc[1], $rc[0], 1), 'a_l_name' => '', 'a_dob' => '1980-01-01',
    'a_email' => '', 'a_phone_mobile' => '', 'a_photo' => '', 'a_uri' => '', 'a_aadhar' => '', 'a_pancard' => '', 'a_voter_id' => '',
    'a_passport' => '', 'a_created_by' => 0, 'a_updated_by' => 0);
  $id = (int) db_insert('dh_applicant')->fields(array_intersect_key($a, array_flip($cols)))->execute();
  db_insert('dh_applicant_attended')->fields(array('aa_applicant' => $id, 'aa_created_by' => 0, 'aa_updated_by' => 0, 'aa_group' => 1,
    'aa_chowky' => 0, 'aa_chair' => 0, 'aa_backrest' => 0, 'aa_group_seat_row' => $rc[0], 'aa_group_seat_col' => $rc[1]))->execute();
}

$_GET['q'] = "seating-section-pdf/$centre/$course";
$_REQUEST = array('sec' => 'g1_M', 'plan' => 'group');
if ($sheets) $_REQUEST['sheets'] = $sheets;
dh_seating_section_pdf();   // prints the PDF and exits
exit;
