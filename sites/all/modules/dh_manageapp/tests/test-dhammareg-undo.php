<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
echo "DhammaReg import: undo\n";
function t_no_mail($type, $a_id, $event) { $GLOBALS['t_mail'][] = (int) $a_id; t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$id = function ($n) use ($tag) { return "ZZQ$tag$n"; };
$people = array(
  dreg_student($id(1), array('FirstName' => 'Zzqundo', 'LastName' => "P$tag", 'EmailAddress' => "zzqundo$tag@example.invalid", 'Comments' => 'Old note')),
  dreg_student($id(2)), dreg_student($id(3)),
);
$enr = array(
  dreg_enroll($id(1), '10day', '2016-03-02', '2016-03-13'),
  dreg_enroll($id(2), '10day', '2016-03-02', '2016-03-13', 'Left early'),
  dreg_enroll($id(3), '3DayOld', '2017-07-05', '2017-07-08'),
);
$st = dh_dreg_read_students(dreg_write_csv("$dir/s.csv", dreg_student_head(), $people));
$sel = dh_dreg_select(dh_dreg_read_enrollments(dreg_write_csv("$dir/e.csv", dreg_enroll_head(), $enr)), $st['people']);
$uid = dh_system_uid();
$tables = array('dh_course', 'dh_course_log', 'dh_course_stat', 'dh_applicant', 'dh_applicant_attended', 'dh_applicant_extra', 'dh_applicant_course',
  'dh_applicant_reviews', 'dh_import_log', 'dh_student', 'dh_student_course', 'dh_student_course_input');
$count = function () use ($tables) { $o = array(); foreach ($tables as $t) $o[$t] = (int) db_query("select count(*) from $t")->fetchField(); return $o; };

// Apply, then undo: every table is back; the empty box the import filled on an existing student is empty again.
t_in_txn(function () use ($st, $sel, $id, $uid, $tag, $count) {
  $cen = t_make_centre();
  $old = t_make_student(array('s_f_name' => 'Zzqundo', 's_l_name' => "P$tag", 's_email' => "zzqundo$tag@example.invalid", 's_lang_1' => '', 's_occupation' => 'Teacher'));
  $before = $count();
  $batch = 'dreg-20991231-000004';
  $s = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => $batch, 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq($s['stopped'], '', 'the import ran');
  t_eq(db_query('select s_lang_1 from dh_student where s_id = :s', array(':s' => $old))->fetchField(), 'Hindi', 'the import filled an empty box of the existing student');
  $apps = db_query("select il_row from dh_import_log where il_batch = :b and il_table = 'dh_applicant'", array(':b' => $batch))->fetchCol();
  $mid = $count();
  $d = dh_dreg_undo($batch, FALSE, $uid);
  t_eq(array($d['log_rows']['dh_applicant'], $d['log_rows']['dh_course'], $d['applications_kept']), array(3, 2, 0), 'the undo dry run counts');
  t_ok(!empty($d['students']['created']) && !empty($d['students']['course-added']), 'and the student change log rows it would reverse');
  t_eq($count(), $mid, 'the undo dry run writes nothing');
  $u = dh_dreg_undo($batch, TRUE, $uid);
  t_eq(array($u['applications_deleted'], $u['applications_kept'], $u['courses_deleted'], $u['courses_kept'], $u['students']['_failed']), array(3, 0, 2, 0, 0), 'undo counts');
  t_eq($count(), $before, 'every table is back to its count before the import');
  t_eq(db_query('select s_lang_1 from dh_student where s_id = :s', array(':s' => $old))->fetchField(), '', 'the filled box is empty again');
  t_eq(db_query("select count(*) from dh_log where l_module = 'Applicant' and l_identifier in (:a)", array(':a' => $apps))->fetchField(), 0, 'the status log rows of the applications are gone');
  t_eq(db_query('select count(*) from dh_import_log where il_batch = :b', array(':b' => $batch))->fetchField(), 0, 'the import log of the batch is empty');
});

// Staff work is never lost: a changed application and one with a staff review are kept, with their rows and courses.
t_in_txn(function () use ($st, $sel, $id, $uid) {
  $cen = t_make_centre();
  $batch = 'dreg-20991231-000005';
  dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => $batch, 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  $app = function ($key) use ($batch) { return (int) db_query("select il_row from dh_import_log where il_batch = :b and il_table = 'dh_applicant' and il_key = :k", array(':b' => $batch, ':k' => $key))->fetchField(); };
  $staff = $uid == 1 ? 2 : 1;                              // any user but the import's own
  $changed = $app($id(3) . '|THA|3DayOld|2017-07-05|2017-07-08');
  $reviewed = $app($id(1) . '|THA|10day|2016-03-02|2016-03-13');
  db_update('dh_applicant')->fields(array('a_updated' => date('Y-m-d H:i:s'), 'a_updated_by' => $staff))->condition('a_id', $changed)->execute();
  db_insert('dh_applicant_reviews')->fields(array('ar_applicant' => $reviewed, 'ar_review' => 'staff note', 'ar_user' => $staff, 'ar_created' => date('Y-m-d H:i:s'), 'ar_center' => $cen))->execute();
  t_eq(db_query("select count(*) from dh_import_log where il_batch = :b", array(':b' => $batch))->fetchField(), 15, '15 import log rows before the undo');
  $d = dh_dreg_undo($batch, FALSE, $uid);
  t_eq($d['applications_kept'], 2, 'the dry run says 2 applications would be kept');
  $u = dh_dreg_undo($batch, TRUE, $uid);
  t_eq(array($u['applications_deleted'], $u['applications_kept'], $u['courses_deleted'], $u['courses_kept']), array(1, 2, 0, 2), 'the 2 staff-touched applications and their courses are kept');
  t_eq(db_query('select count(*) from dh_applicant_attended where aa_applicant in (:a)', array(':a' => array($changed, $reviewed)))->fetchField(), 2, 'with their rows');
  t_eq(db_query('select count(*) from dh_applicant_reviews where ar_applicant = :a', array(':a' => $reviewed))->fetchField(), 2, 'and both review comments');
  t_eq(db_query("select count(*) from dh_import_log where il_batch = :b", array(':b' => $batch))->fetchField(), 11, 'their import log rows stay (they are still DhammaReg records)');
  t_eq(db_query('select count(*) from dh_student_course where sc_applicant in (:a)', array(':a' => array($changed, $reviewed)))->fetchField(), 0, 'known limitation: their student records go with the batch (Reopen + Finalize brings them back, with no email)');
});
t_done();
