<?php
// A long-course application typed in by the centre (Add application, source Manual) (owner, 16 Dec 2026).
// It waits for the Recommending AT, so it must not get a confirmation number yet. Before the fix the save gave it one
// (as for a short-course Manual entry, which is confirmed at once), then set R-ATReview and kept the number: the
// search list showed "R-ATReview (OM24)" and the Received WhatsApp carried the number.
// The REAL save (dh_ma_applicant_form_submit) runs and is stopped right after the applicant row is written (a made-up
// column makes the next table's write fail), so no PDF, letter or redirect. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-manual-conf-no.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  $lc_type = (int) db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '20-DayOSC' and td_val3 = 'LC'")->fetchField();
  $short_type = (int) db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '10-Day' and ifnull(td_val3,'') <> 'LC'")->fetchField();
  t_ok($lc_type > 0 && $short_type > 0, 'setup: a long-course type (20-DayOSC) and a short-course type (10-Day) exist');
  $centre = t_make_centre();
  $future = array('c_center' => $centre, 'c_combined_seat_course' => 0, 'c_start' => date('Y-m-d', strtotime('+30 days')), 'c_end' => date('Y-m-d', strtotime('+50 days')));
  $lc = t_make_course(array('c_course_type' => $lc_type) + $future);
  $short = t_make_course(array('c_course_type' => $short_type) + $future);
  // The made-up centre's own letters, so the letter the save asks for is found (and captured, never sent).
  foreach (array('Received', 'Confirmed') as $ev) {
    $now = date('Y-m-d H:i:s');
    db_insert('dh_letter')->fields(array('l_center' => $centre, 'l_event' => $ev, 'l_course_type' => 0, 'l_name' => "Zzqtest $ev",
      'l_subject' => 'Zzqtest subject', 'l_body' => 'Zzqtest body [ConfirmationNo]', 'l_sms' => '', 'l_deleted' => 0,
      'l_created' => $now, 'l_created_by' => 777140, 'l_updated' => $now, 'l_updated_by' => 777140))->execute();
  }

  // Add an application through the real save; returns its saved row (status, number) and the letters it asked for.
  $add = function ($course, $source, $over = array()) use ($centre) {
    static $n = 0; $n++;
    $first = "Zzqconf$n";
    $_GET['q'] = "app/add/$centre/$course";
    drupal_static_reset('arg');
    $input = $over + array('a_f_name' => $first, 'a_l_name' => 'Person', 'a_gender' => 'M', 'a_type' => 'Student', 'a_old' => 1, 'a_source' => $source,
      'a_country' => 'ZZ', 'a_state' => 'Q1', 'a_city' => '', 'a_zip' => '', 'a_friend_family_details' => '', 'attending' => 0,
      'ae_zzq_no_such_column' => 'stop here', 'a_dob' => '1970-01-01', 'a_email' => 'zzqtest@example.invalid', 'a_phone_mobile' => '', 'a_photo' => '', 'a_uri' => '',
      'a_aadhar' => '', 'a_pancard' => '', 'a_voter_id' => '', 'a_passport' => '')
      + array_fill_keys(array('ae_desc_medication', 'ae_desc_physical', 'ae_desc_mental', 'ae_desc_addiction_past', 'ae_desc_addiction_current',
        'ae_desc_other_technique', 'ae_ch_course_detail', 'ae_ch_practice_detail', 'ae_pregnant_detail'), '');
    $fs = array('input' => $input, 'values' => $input);
    $GLOBALS['dh_letter_capture'] = array();   // letters recorded, never sent
    $err = '';
    try { dh_ma_applicant_form_submit(array(), $fs); } catch (Exception $e) { $err = $e->getMessage(); }
    $letters = array();
    foreach ($GLOBALS['dh_letter_capture'] as $l) $letters[] = $l['event'];
    unset($GLOBALS['dh_letter_capture']);
    if (strpos($err, 'ae_zzq_no_such_column') === FALSE)
      return array('stopped early: ' . substr($err, 0, 80));
    $row = db_query("select a_status, a_conf_no from dh_applicant where a_f_name = :f and a_center = :c", array(':f' => $first, ':c' => $centre))->fetchAssoc();
    return array('status' => $row['a_status'], 'conf' => (string) $row['a_conf_no'], 'letters' => $letters);
  };
  $next_number = function ($course, $prefix) { return (int) db_query("select s_val from dh_sequence where s_key = :k", array(':k' => "$course-$prefix"))->fetchField(); };

  echo "Long course, typed in by the centre (Manual)\n";
  $r = $add($lc, 'Manual');
  t_eq(isset($r['status']) ? $r['status'] : $r, 'R-ATReview', 'M1 it waits for the Recommending AT (R-ATReview)');
  t_eq(isset($r['conf']) ? $r['conf'] : $r, '', 'M2 ... and has NO confirmation number');
  t_eq(isset($r['letters']) ? $r['letters'] : $r, array('Received'), 'M3 ... the student gets the Received letter (as before)');
  t_eq($next_number($lc, 'OM'), 0, 'M4 ... no number of the course is used up');
  $r = $add($lc, 'Manual', array('a_old' => 0, 'a_gender' => 'F'));
  t_eq(isset($r['status']) ? array($r['status'], $r['conf']) : $r, array('R-ATReview', ''), 'M5 a new student (NF): the same, no number');
  $r = $add($lc, 'Manual', array('a_type' => 'Sevak'));
  t_eq(isset($r['status']) ? array($r['status'], $r['conf']) : $r, array('R-ATReview', ''), 'M6 a server: the same, no number');

  echo "Unchanged\n";
  $r = $add($short, 'Manual');
  t_eq(isset($r['status']) ? $r['status'] : $r, 'Confirmed', 'U1 short course, Manual: confirmed at once (as before)');
  t_eq(isset($r['conf']) ? $r['conf'] : $r, 'OM1', 'U2 ... with the first number of the course (OM1)');
  t_eq(isset($r['letters']) ? $r['letters'] : $r, array('Confirmed'), 'U3 ... and the confirmation letter');
  $r = $add($short, 'Online');
  t_eq(isset($r['status']) ? array($r['status'], $r['conf']) : $r, array('Received', ''), 'U4 short course, not Manual: Received, no number');
  $r = $add($lc, 'Online');
  t_eq(isset($r['status']) ? array($r['status'], $r['conf'], $r['letters']) : $r, array('R-ATReview', '', array('Received')), 'U5 long course, not Manual: R-ATReview, no number, Received letter');

  echo "The page code\n";
  $src = file_get_contents(__DIR__ . '/../inc/application.inc');
  t_ok(substr_count($src, "FROM dh_course left join dh_type_detail on c_course_type=td_id where c_id=:c_id") == 1, 'P1 the course kind is looked up once in the Add save');
});
t_done();
