<?php
require __DIR__ . '/lib.php';
require_once dirname(__DIR__) . '/inc/dhammareg-import.inc';
echo "DhammaReg import: student records\n";
// The letter function for the test: any call fails the test.
function t_no_mail($type, $a_id, $event) { $GLOBALS['t_mail'][] = (int) $a_id; t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$uid = dh_system_uid();
t_in_txn(function () use ($uid) {
  $batch = 'dreg-20991231-000001';
  $tag = mt_rand(100000, 999999);
  $c = t_make_course(array('c_finalized' => 1, 'c_finalize_mail' => 0, 'c_combined_seat_course' => 0));
  $old = t_make_student(array('s_f_name' => 'Zzqlink', 's_l_name' => "Person$tag", 's_email' => "zzqlink$tag@example.invalid",
    's_occupation' => 'Teacher', 's_phone_mobile' => '9000000001', 's_lang_1' => '', 's_first' => 0));
  $a1 = t_make_applicant($c, array('a_f_name' => 'Zzqlink', 'a_l_name' => "Person$tag", 'a_email' => "zzqlink$tag@example.invalid", 'a_occupation' => 'Farmer',
    'a_phone_mobile' => '9000000002', 'a_lang_1' => 'Hindi', 'a_old' => 0, 'a_attended_mail' => '2001-01-01 00:00:00'));
  $a2 = t_make_applicant($c, array('a_f_name' => 'Zzqnew', 'a_l_name' => "Person$tag", 'a_attended_mail' => '2001-01-01 00:00:00'));
  $a3 = t_make_applicant($c, array('a_f_name' => 'Zzqleft', 'a_l_name' => "Person$tag", 'a_attended' => 0, 'a_status' => 'Left', 'a_attended_mail' => '2001-01-01 00:00:00'));
  $GLOBALS['t_mail'] = array();
  t_ok(!dh_dreg_course_synced($c), 'a course without the note is not done yet');
  $s = dh_dreg_sync_course($c, $batch, $uid, 't_no_mail');
  t_eq(array($s['students'], $s['errors'], $s['emails'], $s['mail_failed'], $s['students_new']), array(2, 0, 0, 0, 1), '2 attended students, 1 new, no errors, no letters');
  t_eq($GLOBALS['t_mail'], array(), 'the letter function was never called');
  $sc = db_query('select sc_applicant, sc_student from dh_student_course where sc_course = :c', array(':c' => $c))->fetchAllKeyed();
  t_eq($sc[$a1], $old, 'the existing student is linked');
  t_ok(!isset($sc[$a3]), 'a Left application gets no student course record');
  $st = db_query('select s_occupation, s_phone_mobile, s_lang_1, from_migration_script, s_first from dh_student where s_id = :s', array(':s' => $old))->fetchAssoc();
  t_eq(array($st['s_occupation'], $st['s_phone_mobile'], $st['s_lang_1']), array('Teacher', '9000000001', 'Hindi'), 'an existing student keeps what they had; only empty boxes are filled');
  t_eq($st['s_first'], '0', 'an existing student keeps the first-course flag');
  t_eq($st['from_migration_script'], 'No', 'an existing student gets no DhammaReg mark');
  t_eq(db_query('select from_migration_script from dh_student where s_id = :s', array(':s' => $sc[$a2]))->fetchField(), 'DhammaReg', 'a new student gets the DhammaReg mark');
  t_eq(db_query('select count(*) from dh_applicant where a_id in (:a) and a_attended_mail = :m', array(':a' => array($a1, $a2, $a3), ':m' => '2001-01-01 00:00:00'))->fetchField(), 3, 'the mailed dates stay as they were');
  $note = db_query("select crl_new from dh_course_log where crl_course = :c and crl_field = 'finalize_summary' order by crl_id desc limit 1", array(':c' => $c))->fetchField();
  t_eq(strpos($note, "DhammaReg import $batch (no emails): 2 students: 2 added"), 0, 'the course note');
  t_ok(strpos($note, '0 emails sent') !== FALSE, 'the note says no email was sent');
  t_ok(dh_dreg_course_synced($c), 'the course now counts as done');
  t_eq(db_query("select count(*) from dh_student_log where sl_batch = :b and sl_course = :c and sl_action = 'created'", array(':b' => $batch, ':c' => $c))->fetchField(), 1, 'the new student is in the student change log (the undo uses it)');

  // A 1-Day course: no student records, only the note.
  $one = t_make_course(array('c_course_type' => db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '1-DayOSC'")->fetchField(),
    'c_finalized' => 1, 'c_combined_seat_course' => 0));
  t_make_applicant($one, array('a_l_name' => "One$tag"));
  $s1 = dh_dreg_sync_course($one, $batch, $uid, 't_no_mail');
  t_eq($s1['students'], 0, 'a 1-Day course gets no student records');
  t_eq(db_query('select count(*) from dh_student_course where sc_course = :c', array(':c' => $one))->fetchField(), 0, 'none written');
  t_eq(db_query("select crl_new from dh_course_log where crl_course = :c and crl_field = 'finalize_summary' order by crl_id desc limit 1", array(':c' => $one))->fetchField(),
    "DhammaReg import $batch (no emails): a 1-Day course, no student records", 'its note');
  t_ok(dh_dreg_course_synced($one), 'and it counts as done');
  t_ok(lock_may_be_available(dh_finalize_lock_name($c)), 'the course finalize lock is free again');

  // Without fill_only nothing changes for finalize and the back-fill: the same match overwrites, as before.
  $c2 = t_make_course(array('c_finalized' => 1, 'c_combined_seat_course' => 0));
  $old2 = t_make_student(array('s_f_name' => 'Zzqplain', 's_l_name' => "Person$tag", 's_email' => "zzqplain$tag@example.invalid", 's_occupation' => 'Teacher'));
  t_make_applicant($c2, array('a_f_name' => 'Zzqplain', 'a_l_name' => "Person$tag", 'a_email' => "zzqplain$tag@example.invalid", 'a_occupation' => 'Farmer', 'a_attended_mail' => '2001-01-01 00:00:00'));
  dh_course_sync($c2, array('mail' => FALSE, 'files' => 'none', 'mail_fn' => 't_no_mail'));
  t_eq(db_query('select s_occupation from dh_student where s_id = :s', array(':s' => $old2))->fetchField(), 'Farmer', 'without fill_only the sync works as before');
});
t_done();
