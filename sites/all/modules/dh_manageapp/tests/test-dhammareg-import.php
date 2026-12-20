<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
// A made-up location code: the real Thali import (THA) on this machine has courses on some of these dates.
$GLOBALS['dreg_location'] = 'ZZQ';
echo "DhammaReg import: courses and applications\n";
function t_no_mail($type, $a_id, $event) { $GLOBALS['t_mail'][] = (int) $a_id; t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$id = function ($n) use ($tag) { return "ZZQ$tag$n"; };
// 1 completes twice (counts + comment on the latest), 2 leaves early, 3 serves, 4 = person 1 under another old ID,
// 5 only an OSProgram course, 6 in a course DIPI already has, 7 in an unknown course type.
$people = array(
  dreg_student($id(1), array('FirstName' => 'Zzqone', 'LastName' => "P$tag", 'EmailAddress' => "zzqone$tag@example.invalid", 'Comments' => "Knee pain\nUses chair", 'NumberSat' => '5')),
  dreg_student($id(2)), dreg_student($id(3)),
  dreg_student($id(4), array('FirstName' => 'Zzqone', 'LastName' => "P$tag", 'EmailAddress' => "zzqone$tag@example.invalid")),
  dreg_student($id(5), array('NumberSat' => '7')), dreg_student($id(6)), dreg_student($id(7)),
);
$enr = array(
  dreg_enroll($id(1), '10day', '2016-03-02', '2016-03-13'),
  dreg_enroll($id(2), '10day', '2016-03-02', '2016-03-13', 'Left early', array('LeftEarlyReason' => 'emergency')),
  dreg_enroll($id(3), '10day', '2016-03-02', '2016-03-13', 'Completed', array('Sitting' => '0')),
  dreg_enroll($id(1), '3DayOld', '2018-07-05', '2018-07-08'),
  dreg_enroll($id(4), '3DayOld', '2019-07-05', '2019-07-08'),
  dreg_enroll($id(5), 'OSProgram', '2017-01-06', '2017-01-08'),
  dreg_enroll($id(6), '10day', '2020-02-05', '2020-02-16'),
  dreg_enroll($id(7), 'Zzqnew', '2020-03-05', '2020-03-06'),
  dreg_enroll($id(2), '10day', '2017-03-02', '2017-03-13', 'No-Show'),
);
$st = dh_dreg_read_students(dreg_write_csv("$dir/s.csv", dreg_student_head(), $people));
$sel = dh_dreg_select(dh_dreg_read_enrollments(dreg_write_csv("$dir/e.csv", dreg_enroll_head(), $enr)), $st['people']);
$uid = dh_system_uid();
t_in_txn(function () use ($st, $sel, $id, $uid) {
  $n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };
  $tables = array('dh_course', 'dh_course_log', 'dh_applicant', 'dh_applicant_attended', 'dh_applicant_extra', 'dh_applicant_course', 'dh_applicant_reviews',
    'dh_import_log', 'dh_student', 'dh_student_course');
  $count = function () use ($tables, $n) { $o = array(); foreach ($tables as $t) $o[$t] = $n("select count(*) from $t"); return $o; };
  $cen = t_make_centre();
  $ten = $n("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '10-Day'");
  $clash = t_make_course(array('c_center' => $cen, 'c_course_type' => $ten, 'c_start' => '2020-02-05', 'c_end' => '2020-02-16', 'c_combined_seat_course' => 0));
  t_make_course(array('c_center' => $cen, 'c_course_type' => $ten, 'c_start' => '2016-03-02', 'c_end' => '2016-03-13', 'c_deleted' => 1, 'c_combined_seat_course' => 0));

  // Dry run: counts only, nothing written, no personal data in the lines.
  $before = $count();
  $lines = array();
  $d = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'out' => function ($l) use (&$lines) { $lines[] = $l; }));
  t_eq($count(), $before, 'a dry run writes nothing');
  t_eq(array($d['courses'], $d['courses_new'], $d['courses_refused'], $d['applications_new'], $d['attended'], $d['left'], $d['reviews'], $d['old_rows']),
    array(6, 4, 2, 6, 5, 1, 1, 5), 'dry run counts (a deleted DIPI course never clashes)');
  t_eq(array($d['people_linked'], $d['people_new']), array(0, 4), 'dry run: 4 people would get a student record (one person under two IDs counts twice here)');
  t_eq(array_keys($d['unknown_types']), array('Zzqnew'), 'the unknown course type is listed');
  t_ok(strpos(implode("\n", $d['refused']), "DIPI already has course $clash") !== FALSE, 'the course DIPI already has is refused');
  t_ok(strpos(implode("\n", $lines), 'Zzq' . 'one') === FALSE && strpos(implode("\n", $lines), 'example.invalid') === FALSE, 'no names or emails in the lines');
  $lim = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'limit' => 1));
  t_eq($lim['courses_new'] + $lim['courses_reused'] + $lim['courses_refused'], 1, 'limit: only the first course');
  $stop = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => 'dreg-20991231-000009', 'uid' => $uid, 'mail_fn' => 't_no_mail',
    'tick' => function () { return FALSE; }));
  t_ok(strpos($stop['stopped'], 'the lock was lost') === 0, 'a lost lock stops the run');
  t_eq($count(), $before, 'and nothing was written');
  $threw = FALSE;
  try { dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => 'x')); } catch (Exception $e) { $threw = TRUE; }
  t_ok($threw, 'an apply without a proper batch id is refused');

  // Apply.
  $GLOBALS['t_mail'] = array();
  $batch = 'dreg-20991231-000002';
  $s = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => $batch, 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq($s['stopped'], '', 'the run did not stop');
  t_eq(array($s['courses_new'], $s['courses_refused'], $s['applications_new'], $s['courses_synced'], $s['students'], $s['students_new']),
    array(4, 2, 6, 4, 5, 3), 'apply counts: person 1 and 4 become one student');
  t_eq($GLOBALS['t_mail'], array(), 'the letter function was never called');

  $cs = db_query("select c.*, il.il_key from dh_import_log il join dh_course c on c.c_id = il.il_row where il.il_batch = :b and il.il_table = 'dh_course' order by c.c_start",
    array(':b' => $batch))->fetchAll(PDO::FETCH_ASSOC);
  t_eq(count($cs), 4, '4 courses in the import log');
  $ok = TRUE;
  foreach ($cs as $c)
    $ok = $ok && $c['c_center'] == $cen && $c['from_migration'] === 'DhammaReg' && $c['c_finalized'] == 1 && $c['c_processed'] == 1 && $c['c_finalize_mail'] == 0
      && $c['c_finalize_requested'] == 0 && $c['c_status_nm'] === 'Closed' && $c['c_status'] === 'Closed' && substr($c['c_finalized_tstamp'], 0, 10) === $c['c_end']
      && $c['c_comments'] === "DhammaReg import $batch";
  t_ok($ok, 'every course: this centre, the DhammaReg mark, finalized, processed (never sent to dhamma.org), no finalize mail, closed');
  t_ok(strpos($cs[1]['c_name'], '/ OSProgram /') !== FALSE, 'the OSProgram course is titled with its DhammaReg name');
  t_ok(strpos($cs[0]['c_name'], 'OSProgram') === FALSE && $cs[0]['c_description'] === NULL, 'a 10-day course has its normal title');
  t_eq($cs[0]['il_key'], 'ZZQ|10day|2016-03-02|2016-03-13', 'the course key in the log');

  $apps = db_query("select a.*, aa.aa_left, aa.aa_left_comment, il.il_key from dh_import_log il join dh_applicant a on a.a_id = il.il_row
    join dh_applicant_attended aa on aa.aa_applicant = a.a_id where il.il_batch = :b and il.il_table = 'dh_applicant'", array(':b' => $batch))->fetchAllAssoc('il_key', PDO::FETCH_ASSOC);
  t_eq(count($apps), 6, '6 applications');
  t_eq(array_values(array_unique(array_map(function ($a) { return var_export($a['a_m_name'], TRUE); }, $apps))), array("''"), 'every saved application has an empty middle name, not a missing one');
  t_eq((int) db_query("select count(*) from dh_student s join dh_student_log l on l.sl_student = s.s_id where l.sl_batch = :b and l.sl_action = 'created' and s.s_m_name is null", array(':b' => $batch))->fetchField(), 0, 'no new student record has a missing middle name');
  $a1 = $apps[$id(1) . '|ZZQ|10day|2016-03-02|2016-03-13'];
  $a1b = $apps[$id(1) . '|ZZQ|3DayOld|2018-07-05|2018-07-08'];
  $a2 = $apps[$id(2) . '|ZZQ|10day|2016-03-02|2016-03-13'];
  $a3 = $apps[$id(3) . '|ZZQ|10day|2016-03-02|2016-03-13'];
  $a4 = $apps[$id(4) . '|ZZQ|3DayOld|2019-07-05|2019-07-08'];
  $a5 = $apps[$id(5) . '|ZZQ|OSProgram|2017-01-06|2017-01-08'];
  t_eq(array($a1['a_status'], $a1['a_attended'], $a1['a_type'], $a1['a_source'], $a1['a_source_id'], $a1['a_conf_no'], substr($a1['a_created'], 0, 10)),
    array('Attended', 1, 'Student', 'DhammaReg', $id(1), NULL, '2016-03-02'), 'a completed sitter');
  t_eq(array($a2['a_status'], $a2['a_attended'], $a2['aa_left'], $a2['aa_left_comment']), array('Left', 0, 1, 'Left early (DhammaReg): emergency'), 'a left-early sitter');
  t_eq(array($a3['a_type'], $a3['a_old']), array('Sevak', 1), 'a server');
  $ids = array_column($apps, 'a_id');
  t_eq($n('select count(*) from dh_applicant where a_id in (:a) and a_attended_mail is null', array(':a' => $ids)), 0, 'every application is dated as mailed');
  $ac = db_query('select ac_applicant, ac_10d from dh_applicant_course where ac_applicant in (:a)', array(':a' => $ids))->fetchAllKeyed();
  t_eq(count($ac), 5, 'old-student counts on 5 applications (one per person)');
  t_ok(isset($ac[$a1b['a_id']]) && !isset($ac[$a1['a_id']]), "on the person's latest application only");
  t_eq($ac[$a1b['a_id']], 5, 'courses sat as the 10-day count');
  $rv = db_query('select ar_applicant, ar_review, ar_user from dh_applicant_reviews where ar_applicant in (:a)', array(':a' => $ids))->fetchAll(PDO::FETCH_ASSOC);
  t_eq(count($rv), 1, 'one review comment');
  t_eq(array($rv[0]['ar_applicant'], $rv[0]['ar_user']), array($a1b['a_id'], $uid), 'on the latest application, by the System user');
  t_eq($rv[0]['ar_review'], "<p><strong>From DhammaReg (old system):</strong><br>Knee pain<br>\nUses chair</p>", 'the comment in full');
  t_eq($n("select count(distinct l_identifier) from dh_log where l_module = 'Applicant' and l_identifier in (:a) and l_user = :u", array(':a' => $ids, ':u' => $uid)), 6, 'every application has its status log row, by the System user (the insert trigger)');
  t_eq($n("select count(*) from dh_import_log where il_batch = :b", array(':b' => $batch)), 4 + 6 * 3 + 5 + 1, 'import log: courses + 3 rows per application + 5 old-student rows + 1 review');

  $sc = db_query('select sc_applicant, sc_student from dh_student_course where sc_applicant in (:a)', array(':a' => $ids))->fetchAllKeyed();
  t_eq(count($sc), 5, '5 student course records (the Left application has none)');
  t_eq($sc[$a4['a_id']], $sc[$a1['a_id']], 'two old IDs of one person end up as one student');
  t_eq($n("select count(*) from dh_student where s_id in (:s) and from_migration_script = 'DhammaReg'", array(':s' => array_values($sc))), 3, 'the 3 new students carry the DhammaReg mark');
  t_eq($n('select sci_10d from dh_student_course_input where sci_student = :s order by sci_id desc limit 1', array(':s' => $sc[$a5['a_id']])), 7, "the student's course numbers come from the latest application");
  t_eq($n('select count(*) from dh_course_log where crl_course in (:c) and crl_new like :t', array(':c' => array_column($cs, 'c_id'), ':t' => "DhammaReg import $batch (no emails): %")), 4, 'each course has its student-record note');

  // A second run (new batch) adds nothing and re-syncs nothing.
  $mid = $count();
  $s2 = dh_dreg_import($sel, $st['people'], array('centre' => $cen, 'apply' => TRUE, 'batch' => 'dreg-20991231-000003', 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq(array($s2['courses_reused'], $s2['courses_new'], $s2['applications_new'], $s2['applications_done'], $s2['courses_synced'], $s2['stopped']),
    array(4, 0, 0, 6, 0, ''), 'a second run skips what is there');
  t_eq($count(), $mid, 'and writes nothing');

  // A course imported before and deleted since is refused, never made again.
  db_update('dh_course')->fields(array('c_deleted' => 1))->condition('c_id', $cs[0]['c_id'])->execute();
  $d3 = dh_dreg_import($sel, $st['people'], array('centre' => $cen));
  t_ok(strpos(implode("\n", $d3['refused']), 'imported before as course ' . $cs[0]['c_id']) !== FALSE, 'a deleted imported course is refused');
});
t_done();
