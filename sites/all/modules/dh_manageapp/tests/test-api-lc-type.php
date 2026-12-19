<?php
// VRI app long-course applications (owner, 19 Dec 2026). For "most recent course" and "last long course" the app
// sends the course type's NAME ("10 Day Special Course", 21 letters), but the column holds 20 and DIPI stores the
// CODE ("10-DaySpecial") everywhere else. The save then failed half way and left a blank applicant row behind, one
// more for every retry. Now: a known name becomes its code, any other value is kept as sent, a value that is still
// too long is refused before anything is saved, and the four application rows are saved together or not at all.
// Nothing is sent: the full API call runs only on input it must refuse before saving, and the save step is tested
// on its own. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-api-lc-type.php
require __DIR__ . '/lib.php';

echo "A course type name becomes its code\n";
t_eq(_api_lc_course_type_code('10 Day Special Course'), '10-DaySpecial', '10 Day Special Course');
t_eq(_api_lc_course_type_code('10 Day Executive Course'), '10-DayExecutive', '10 Day Executive Course');
t_eq(_api_lc_course_type_code('10 Day Course'), '10-Day', '10 Day Course');
t_eq(_api_lc_course_type_code('STP Course'), 'Satipatthana', 'STP Course');
t_eq(_api_lc_course_type_code('Gratitude Course'), 'TSC', 'Gratitude Course');
t_eq(_api_lc_course_type_code(' 10 Day Special Course '), '10-DaySpecial', 'spaces around a name');
t_eq(_api_lc_course_type_code('10-Day'), '10-Day', 'a code stays as it is');
t_eq(_api_lc_course_type_code('Satipatthana Sutta'), 'Satipatthana Sutta', 'an unknown value stays as sent');
t_eq(_api_lc_course_type_code(''), '', 'empty stays empty');

t_in_txn(function () {
  $centre = t_make_centre();
  $type = (int) db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '30-DayOSC'")->fetchField();
  $open = array_fill_keys(array('c_status', 'c_status_nm', 'c_status_nf', 'c_status_om', 'c_status_of', 'c_status_svr_m', 'c_status_svr_f'), 'Open');
  $course = t_make_course(array('c_center' => $centre, 'c_course_type' => $type, 'c_combined_seat_course' => 0,
    'c_start' => date('Y-m-d', strtotime('+60 days')), 'c_end' => date('Y-m-d', strtotime('+90 days'))) + $open);
  $tables = array('dh_applicant', 'dh_applicant_extra', 'dh_applicant_course', 'dh_applicant_lc');
  $counts = function () use ($tables) {
    $n = array();
    foreach ($tables as $t) $n[$t] = (int) db_query("select count(*) from $t")->fetchField();
    return $n;
  };

  // The full API call, with a made-up old student applying for the 30-day course. Only the long-course answers vary.
  $post = function ($lc) use ($centre, $course) {
    $v = $lc + array('type' => 'Student', 'oldstudent' => '1', 'fname' => 'Zzqtest', 'mname' => '', 'lname' => 'Lcperson', 'gender' => 'M',
      'dob' => '1980-01-01', 'mobile' => '919000000001', 'email' => 'zzq@example.invalid', 'zip' => '000000', 'country' => 'ZZ', 'state' => 'Q1',
      'city' => 'Zzqcity', 'address' => 'Zzq address', 'education' => 'Zzq', 'occupation' => 'Zzq', 'designation' => 'Zzq', 'company' => 'Zzq',
      'first_course_location' => 'Zzq', 'first_course_teacher' => 'Zzq', 'first_course_year' => '2010', 'practice_details' => '',
      'last_course_teacher' => 'Zzq', 'lang1' => 'English', 'lang1_level' => 'Good', 'lang2' => '', 'lang2_level' => '', 'seva_details' => '',
      'mental' => '', 'physical' => '', 'medication' => '', 'intox' => '', 'othermeditaion' => '', 'othermeditaion_old' => '',
      'emergency_relation' => 'Friend', 'last_course_location' => 'Zzq', 'last_course_year' => '2020', 'emergency_name' => 'Zzq',
      'emergency_num' => '9000000002', 'passport' => '', 'voter_id' => '', 'pancard' => '', 'aadhar' => '', 'learn_about_vip' => '',
      'friend_family_details' => '', 'extra' => '', 'lc_committed' => '1', 'lc_2yrs' => '1', 'lc_daily_practice_yrs' => '5',
      'lc_practice_details' => 'Daily', 'lc_precepts' => '1', 'lc_intoxicants' => '0', 'lc_sexual_misconduct' => '0');
    return @_api_post_application($centre, $course, array('data' => http_build_query($v)));
  };
  $too_long = 'Zzq Not A Course Type At All';

  echo "\nA value that is still too long is refused before anything is saved\n";
  $before = $counts();
  t_eq($post(array('lc_recent_sat_type' => $too_long)), array('Result' => 'Error', 'Message' => 'Most Recent Course Sat is not a valid course type'),
    'most recent course: refused with a clear message');
  t_eq($post(array('lc_recent_sat_type' => '10 Day Special Course', 'lc_last_lc_type' => $too_long)),
    array('Result' => 'Error', 'Message' => 'Last Long Course Type Sat is not a valid course type'),
    'last long course: refused (and the most recent course name was accepted as its code)');
  t_eq($post(array('lc_recent_sat_type' => '10-Day', 'lc_last_lc_type' => '10 Day Executive Course')),
    array('Result' => 'Error', 'Message' => 'Last Long Course Sat Date not present'),
    'a long name for the last long course is accepted: the next check (date) is the one that stops it');
  t_eq($counts(), $before, 'nothing was saved');

  // The save step on its own: the four rows of one application.
  $uid = (int) db_query("select td_val1 from dh_type_detail where td_type = 'COURSE-APPLICANT' and td_key = 'COURSE-APPLICANT-UID'")->fetchField();
  $app = array('a_center' => $centre, 'a_course' => $course, 'a_type' => 'Student', 'a_old' => 1, 'a_status' => '', 'a_source' => 'VRI-app',
    'a_f_name' => 'Zzqtest', 'a_l_name' => 'Savestep', 'a_gender' => 'M', 'a_dob' => '1980-01-01', 'a_email' => 'zzq@example.invalid',
    'a_phone_mobile' => '9000000001', 'a_photo' => '', 'a_uri' => '', 'a_aadhar' => '', 'a_pancard' => '', 'a_voter_id' => '', 'a_passport' => '',
    'a_attended' => 0, 'a_created_by' => $uid, 'a_updated_by' => $uid, 'a_created' => date('Y-m-d H:i:s'), 'a_updated' => date('Y-m-d H:i:s'));
  $ae = array('ae_desc_medication' => '');
  $ac = array('ac_10d' => 0);
  $al = array('al_recent_sat_type' => '10-DaySpecial', 'al_last_lc_type' => '30-DayOSC', 'al_committed' => 1);

  echo "\nThe four rows are saved together\n";
  $before = $counts();
  $id = _api_post_application_save($app, $ae, $ac, $al, $uid);
  t_ok($id > 0, 'the save gives the new application number');
  foreach (array('dh_applicant' => 'a_id', 'dh_applicant_extra' => 'ae_applicant', 'dh_applicant_course' => 'ac_applicant', 'dh_applicant_lc' => 'al_applicant') as $t => $col)
    t_eq((int) db_query("select count(*) from $t where $col = :id", array(':id' => $id))->fetchField(), 1, "one $t row");
  t_eq(db_query("select al_recent_sat_type from dh_applicant_lc where al_applicant = :id", array(':id' => $id))->fetchField(), '10-DaySpecial', 'long-course answer saved');

  echo "\nIf one row fails, none is kept\n";
  $before = $counts();
  $wid = (int) db_query("select max(wid) from watchdog")->fetchField();
  $bad = array('al_recent_sat_type' => str_repeat('Z', 25)) + $al;
  t_eq(_api_post_application_save(array('a_l_name' => 'Failstep') + $app, $ae, $ac, $bad, $uid), 0, 'the save says it failed');
  t_eq($counts(), $before, 'no applicant, extra, course or long-course row is left behind');
  $log = db_query("select type, message, variables from watchdog where wid > :w order by wid", array(':w' => $wid))->fetchAll();
  $text = '';
  foreach ($log as $l) $text .= $l->type . ' ' . $l->message . ' ' . $l->variables . "\n";
  t_ok(strpos($text, 'Services') !== FALSE && stripos($text, 'not saved') !== FALSE, 'the failure is logged');
  t_ok(strpos($text, 'al_recent_sat_type') !== FALSE, 'the log says which answer did not fit');
  t_ok(strpos($text, 'Failstep') === FALSE && strpos($text, 'zzq@example.invalid') === FALSE, 'the log holds no name or email');
});

t_done();
