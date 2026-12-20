<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-courses.inc';
echo "DhammaReg course data: centres, split, teachers, undo\n";
// Made-up location code: the real Thali import on this machine has THA courses on real dates.
$GLOBALS['dreg_location'] = 'ZZQ';
function t_no_mail($type, $a_id, $event) { t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$id = function ($n) use ($tag) { return "ZZQ$tag$n"; };
$uid = dh_system_uid();
$n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };

// Six old courses: K1 Nilaya only, K2 Thali only, K3 Thali + an empty Aranya twin, K4 men at Nilaya + women at Aranya,
// K5 men at both Nilaya and Thali (cannot be split without CourseId), K6 not in the course sheet.
$K = array(1 => array('10day', '2011-01-02', '2011-01-13'), 2 => array('10day', '2011-02-02', '2011-02-13'), 3 => array('3DayOld', '2011-03-03', '2011-03-06'),
  4 => array('10day', '2011-04-02', '2011-04-13'), 5 => array('10day', '2011-05-02', '2011-05-13'), 6 => array('10day', '2011-06-02', '2011-06-13'));
$key = function ($k) use ($K) { return 'ZZQ|' . implode('|', $K[$k]); };
$people = array(); $enr = array(); $p = 0;
foreach (array(1 => 'MMF', 2 => 'M', 3 => 'F', 4 => 'MMFFF', 5 => 'MM', 6 => 'M') as $k => $genders)
  foreach (str_split($genders) as $g)
  {
    $p++;
    $people[] = dreg_student($id($p), array('Gender' => $g, 'LastName' => "K$k$g$tag"));
    $enr[] = dreg_enroll($id($p), $K[$k][0], $K[$k][1], $K[$k][2], 'Completed', array('Gender' => $g));
  }
$st = dh_dreg_read_students(dreg_write_csv("$dir/s.csv", dreg_student_head(), $people));
$sel = dh_dreg_select(dh_dreg_read_enrollments(dreg_write_csv("$dir/e.csv", dreg_enroll_head(), $enr)), $st['people']);

// The course sheet, as the converter writes it. Totals: OM_Sit, NM_Sit, OF_Sit, NF_Sit, M_PT, F_PT, OM_Serve, OF_Serve, M_Serve_PT, F_Serve_PT.
$crow = function ($cid, $k, $site, $m, $f) use ($K) {
  return array($cid, 'ZZQ', $K[$k][0], $K[$k][1], $K[$k][2], $site, 0, 0, $m, 0, $f, 0, 0, 0, 0, 0, 0, 0);
};
$sheet_rows = array(
  $crow("C1$tag", 1, 'Zz Nilaya', 2, 1), $crow("C2$tag", 2, 'Zz Thali', 1, 0),
  $crow("C3$tag", 3, 'Zz Thali', 0, 1), $crow("C3b$tag", 3, 'Zz Aranya', 0, 0),
  $crow("C4$tag", 4, 'Zz Nilaya', 2, 0), $crow("C4b$tag", 4, 'Zz Aranya', 0, 3),
  $crow("C5$tag", 5, 'Zz Nilaya', 1, 0), $crow("C5b$tag", 5, 'Zz Thali', 1, 0),
);
$cfile = dreg_write_csv("$dir/c.csv", dh_dregc_course_columns(), $sheet_rows);

// --- Reading the files
$c = dh_dregc_read_courses($cfile);
t_eq(count($c['courses']), 8, 'the course file: 8 courses');
t_eq($c['courses'][0]['key'], $key(1), 'each course gets the import course key (location|type|start|end)');
t_eq(array($c['courses'][0]['OM_Sit_Total'], $c['courses'][0]['OF_Sit_Total']), array(2, 1), 'totals are numbers');
t_eq(dh_dregc_people($c['courses'][5]), array('M' => 0, 'F' => 3), 'people by gender from the totals (sit, part-time and serve)');
$bad = dreg_write_csv("$dir/bad.csv", array('CourseId', 'LocationId'), array(array('X', 'ZZQ')));
$err = '';
try { dh_dregc_read_courses($bad); } catch (Exception $e) { $err = $e->getMessage(); }
t_ok(strpos($err, 'CourseTypeId') !== FALSE, 'a course file without the needed columns is refused, naming a missing column');
$bd = dreg_write_csv("$dir/bd.csv", dh_dregc_course_columns(), array(array_replace($crow('CX', 1, 'Zz Thali', 1, 0), array(3 => '02/01/2011'))));
t_eq(dh_dregc_read_courses($bd), array('courses' => array(), 'skipped' => 1), 'a row with an unreadable date is skipped and counted, never guessed');

// --- The decision for one course, from its sheet courses (no database)
$sc = function ($cid, $site, $m, $f) { return array_merge(array_fill_keys(dh_dregc_totals(), 0), array('CourseId' => $cid, 'CourseSite' => $site, 'OM_Sit_Total' => $m, 'OF_Sit_Total' => $f)); };
$ds = array('X' => 1, 'Y' => 2, 'Z' => 3);
$dec = function ($group) use ($ds) { $d = dh_dregc_decide($group, $ds, 1); return array($d['decided'], $d['to'], $d['split_gender'], $d['split_to'], $d['targets']); };
t_eq($dec(array($sc('a', 'Y', 5, 0), $sc('b', 'Z', 0, 4), $sc('c', 'X', 0, 0))), array('split', 2, 'F', 3, array('a' => 'orig', 'b' => 'new')),
  'men at Y, women at Z, an empty twin at X: split; the empty twin gets no teachers');
t_eq($dec(array($sc('a', 'Y', 5, 0), $sc('b', 'X', 2, 0), $sc('c', 'Z', 0, 4)))[0], 'wait', 'men at two centres and women at a third: waits');
t_eq($dec(array($sc('a', 'Y', 5, 1), $sc('b', 'Z', 0, 4)))[0], 'wait', 'women at two centres: waits');
t_eq($dec(array($sc('a', 'Y', 0, 0), $sc('b', 'Z', 0, 0)))[0], 'wait', 'two centres and nobody in either: waits (cannot tell)');
t_eq($dec(array($sc('a', 'Y', 3, 2), $sc('b', 'Y', 1, 0))), array('move', 2, '', 0, array('a' => 'orig', 'b' => 'orig')), 'two sheet courses at the same centre: move there');

// The teachers file: one row per teacher per course.
$trow = function ($cid, $tid, $f, $l, $role = 'Conducting') { return array('ZZQ', $cid, $role, $tid, $f, $l); };

t_in_txn(function () use ($st, $sel, $uid, $tag, $key, $cfile, $dir, $trow, $n) {
  $S = t_make_centre(); $N = t_make_centre(); $A = t_make_centre();
  $sites = array('Zz Thali' => $S, 'Zz Nilaya' => $N, 'Zz Aranya' => $A);
  $imp = dh_dreg_import($sel, $st['people'], array('centre' => $S, 'apply' => TRUE, 'batch' => 'dreg-20991231-000031', 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq($imp['stopped'], '', 'the made-up courses were imported');
  $cid = function ($k) use ($key) { return dh_dreg_logged('dh_course', $key($k)); };
  $apps = function ($c, $g = NULL) use ($n) { return $n('select count(*) from dh_applicant where a_course = :c' . ($g ? ' and a_gender = :g' : ''), $g ? array(':c' => $c, ':g' => $g) : array(':c' => $c)); };
  // One review on a K1 application: the review's centre moves with it.
  $k1app = $n('select min(a_id) from dh_applicant where a_course = :c', array(':c' => $cid(1)));
  db_insert('dh_applicant_reviews')->fields(array('ar_applicant' => $k1app, 'ar_review' => 'zzq note', 'ar_user' => $uid, 'ar_created' => date('Y-m-d H:i:s'), 'ar_center' => $S))->execute();

  // --- The plan
  $courses = dh_dregc_read_courses($cfile);
  $plan = dh_dregc_plan($courses['courses'], array('centre' => $S, 'sites' => $sites));
  $by = array(); foreach ($plan['items'] as $it) $by[$it['c_id']] = $it;
  t_eq(count($by), 6, 'the plan covers the 6 imported courses of the centre');
  t_eq(array($by[$cid(1)]['decided'], $by[$cid(1)]['to']), array('move', $N), 'K1: one course in the sheet, at Nilaya: move there');
  t_eq($by[$cid(2)]['decided'], 'stay', 'K2: at Thali: stays');
  t_eq($by[$cid(3)]['decided'], 'stay', 'K3: Thali + an Aranya twin with nobody in it: stays at Thali');
  t_eq(array($by[$cid(4)]['decided'], $by[$cid(4)]['to'], $by[$cid(4)]['split_gender'], $by[$cid(4)]['split_to']), array('split', $N, 'F', $A),
    'K4: men at Nilaya, women at Aranya: the course goes to Nilaya, its women to a new course at Aranya');
  t_eq($by[$cid(5)]['decided'], 'wait', 'K5: men at two centres: waits for the CourseId');
  t_eq($by[$cid(6)]['decided'], 'no_sheet', 'K6: not in the sheet: left as it is');
  t_eq($by[$cid(4)]['targets'], array("C4$tag" => 'orig', "C4b$tag" => 'new'), 'K4: which sheet course is the old DIPI course and which the new one');
  t_eq($plan['unknown_sites'], array(), 'no unknown site names');
  $odd = dh_dregc_plan($courses['courses'], array('centre' => $S, 'sites' => array('Zz Thali' => $S)));
  t_eq($odd['unknown_sites'], array('Zz Nilaya' => 3, 'Zz Aranya' => 2), 'a site name not in the list is reported (so the run is refused)');

  // --- Teachers: made-up DIPI teachers
  $mk = function ($f, $l, $code, $g = 'M') use ($tag) {
    return (int) db_insert('dh_teacher')->fields(array('t_f_name' => $f, 't_l_name' => $l, 't_code' => $code, 't_gender' => $g, 't_status' => 'Active',
      't_created_by' => 0, 't_updated_by' => 0))->execute();
  };
  $t1 = $mk("Zzqone$tag", 'Teacher', "ZQ1$tag");                // name + code agree
  $t2 = $mk("Zzqtwo$tag", 'Teacher', "ZQ2$tag", 'F');           // name only (DIPI has no code for this person in the sheet)
  $t3 = $mk("Zzqthree$tag", 'Teacher', "ZQ3$tag");              // found only by code (name spelled differently in the sheet)
  $t4 = $mk("Zzqfour$tag", 'Teacher', "ZQ4$tag");               // its name matches, but the sheet's code points to t1: conflict
  $tfile = dreg_write_csv("$dir/t.csv", dh_dregc_teacher_columns(), array(
    $trow("C1$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher'), $trow("C1$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher'),      // the same row twice: added once
    $trow("C1$tag", "ZQX$tag", "Zzqtwo$tag", 'Teacher', 'Training'),
    $trow("C4$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher'), $trow("C4b$tag", "ZQX$tag", "Zzqtwo$tag", 'Teacher'),
    $trow("C2$tag", "ZQ3$tag", "Zzqthre$tag", 'Teachr'), $trow("C2$tag", "ZQ1$tag", "Zzqfour$tag", 'Teacher'),
    $trow("C2$tag", "ZQ9$tag", 'Nobody', 'Here'), $trow("C2$tag", '**', '', ''),
    $trow("C5$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher'), $trow("C2$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher', 'Observer'),
  ));
  $tr = dh_dregc_read_teachers($tfile);
  t_eq(count($tr['rows']), 11, 'the teachers file: 11 rows');
  $idx = dh_dregc_teacher_index();
  $m = function ($tid, $f, $l) use ($idx) { return dh_dregc_match(array('TeacherId' => $tid, 'FirstName' => $f, 'LastName' => $l), $idx); };
  t_eq($m("ZQ1$tag", "Zzqone$tag", 'Teacher'), array('how' => 'name+code', 't_id' => $t1), 'name and code agree');
  t_eq($m("ZQX$tag", "ZZQ-two$tag", 'teacher'), array('how' => 'name', 't_id' => $t2), 'name only; case, spaces and signs do not matter');
  t_eq($m("ZQ3$tag", "Zzqthre$tag", 'Teachr'), array('how' => 'code_only', 't_id' => $t3), 'found only by code: listed, not added');
  t_eq($m("ZQ1$tag", "Zzqfour$tag", 'Teacher'), array('how' => 'conflict', 't_id' => 0), 'name says one teacher, code says another: not added');
  t_eq($m("ZQ9$tag", 'Nobody', 'Here'), array('how' => 'not_found', 't_id' => 0), 'not found');
  t_eq($m('**', '', ''), array('how' => 'unknown', 't_id' => 0), '** = teacher not known');

  $tp = dh_dregc_teacher_plan($tr['rows'], $plan['items'], $idx);
  t_eq(count($tp['add']), 4, 'teacher rows to add: C1 x2 (conducting + trainee), C4, C4b');
  t_eq($tp['skipped'], array('duplicate' => 1, 'code_only' => 1, 'conflict' => 1, 'not_found' => 1, 'unknown' => 1, 'course_waits' => 1, 'role' => 1),
    'skipped rows by reason');
  t_eq($tp['lists']['code_only'], array("C2$tag ZQ3$tag"), 'the lists give sheet CourseId + TeacherId only (no names)');

  // --- Dry run writes nothing
  $tables = array('dh_course', 'dh_course_stat', 'dh_applicant', 'dh_applicant_reviews', 'dh_student_course', 'dh_course_teacher', 'dh_import_log', 'dh_log');
  $count = function () use ($tables, $n) { $o = array(); foreach ($tables as $t) $o[$t] = $n("select count(*) from $t"); return $o; };
  $before = $count();
  $dry = dh_dregc_run($courses['courses'], $tr['rows'], array('centre' => $S, 'sites' => $sites, 'apply' => FALSE, 'batch' => 'dregc-20991231-000001', 'uid' => $uid));
  t_eq($count(), $before, 'the dry run writes nothing');
  t_eq(array($dry['courses']['move'], $dry['courses']['split'], $dry['courses']['stay'], $dry['courses']['wait'], $dry['courses']['no_sheet']), array(1, 1, 2, 1, 1), 'dry run: course counts');
  t_eq(array($dry['apps_moved'], $dry['apps_split'], $dry['teachers_added']), array(5, 3, 4), 'dry run: applications to move (K1 3 + K4 men 2), to split (K4 women 3), teacher rows to add');
  t_eq($dry['refused'], '', 'nothing refused');
  $refused = dh_dregc_run($courses['courses'], $tr['rows'], array('centre' => $S, 'sites' => array('Zz Thali' => $S), 'apply' => TRUE, 'batch' => 'dregc-20991231-000009', 'uid' => $uid));
  t_ok($refused['refused'] !== '', 'an unknown site name refuses the whole run');
  t_eq($count(), $before, 'and the refused run wrote nothing');

  // --- Apply
  $batch = 'dregc-20991231-000002';
  $sum = dh_dregc_run($courses['courses'], $tr['rows'], array('centre' => $S, 'sites' => $sites, 'apply' => TRUE, 'batch' => $batch, 'uid' => $uid));
  t_eq(array($sum['apps_moved'], $sum['apps_split'], $sum['teachers_added']), array(5, 3, 4), 'apply: the same counts as the dry run');
  // K1 moved: course, applications, review, student course rows.
  t_eq($n('select c_center from dh_course where c_id = :c', array(':c' => $cid(1))), $N, 'K1 course is at Nilaya');
  t_eq($n('select count(*) from dh_applicant where a_course = :c and a_center = :n', array(':c' => $cid(1), ':n' => $N)), 3, 'K1 applications are at Nilaya');
  t_eq($n('select ar_center from dh_applicant_reviews where ar_applicant = :a', array(':a' => $k1app)), $N, 'the review moved with its application');
  t_eq($n('select count(*) from dh_student_course where sc_course = :c and sc_center = :n', array(':c' => $cid(1), ':n' => $N)), 3, 'K1 student course rows are at Nilaya');
  t_eq($n("select count(*) from dh_course_log where crl_course = :c and crl_field = 'c_center' and crl_old = :s and crl_new = :n and crl_user = :u",
    array(':c' => $cid(1), ':s' => $S, ':n' => $N, ':u' => $uid)), 1, 'the centre change is in the course Change Log, by the system user');
  t_eq($n('select c_center from dh_course where c_id = :c', array(':c' => $cid(2))), $S, 'K2 stays');
  t_eq($n('select c_center from dh_course where c_id = :c', array(':c' => $cid(5))), $S, 'K5 (waits) stays');
  // K4 split.
  $new = $n("select il_row from dh_import_log where il_batch = :b and il_table = 'dh_course_split'", array(':b' => $batch));
  $o = db_query('select * from dh_course where c_id = :c', array(':c' => $cid(4)))->fetchAssoc();
  $w = db_query('select * from dh_course where c_id = :c', array(':c' => $new))->fetchAssoc();
  t_ok($new > 0 && $w, 'K4: a new course was made');
  t_eq(array($o['c_center'], $w['c_center']), array($N, $A), 'K4: the old course is at Nilaya, the new one at Aranya');
  t_eq(array($w['c_course_type'], $w['c_start'], $w['c_end'], $w['c_finalized'], $w['c_processed'], $w['from_migration']),
    array($o['c_course_type'], $o['c_start'], $o['c_end'], '1', '1', 'DhammaReg'), 'the new course: same type and dates, finalized, kept from dhamma.org, DhammaReg mark');
  t_eq(array($apps($cid(4), 'M'), $apps($cid(4), 'F'), $apps($new, 'F'), $apps($new, 'M')), array(2, 0, 3, 0), 'K4: men stay, women are in the new course');
  t_eq($n('select count(*) from dh_applicant where a_course = :c and a_center = :a', array(':c' => $new, ':a' => $A)), 3, 'the women applications are at Aranya');
  t_eq($n('select count(*) from dh_student_course where sc_course = :c and sc_center = :a', array(':c' => $new, ':a' => $A)), 3, 'their student course rows moved too');
  t_eq($n('select count(*) from dh_student_course where sc_course = :c', array(':c' => $cid(4))), 2, 'the old course keeps the men student course rows');
  t_eq($n("select sum(cs_count) from dh_course_stat where cs_course = :c and cs_gender = 'F'", array(':c' => $new)), 3, 'course statistics of the new course');
  t_eq($n("select ifnull(sum(cs_count), 0) from dh_course_stat where cs_course = :c and cs_gender = 'F'", array(':c' => $cid(4))), 0, 'and of the old course (no women now)');
  t_eq($n("select count(*) from dh_course_log where crl_course in (:c) and crl_field = 'dhammareg'", array(':c' => array($cid(4), $new))), 2, 'a note on both courses');
  // Teachers.
  $ct = db_query('select * from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $cid(1), ':t' => $t1))->fetchAssoc();
  t_eq(array($ct['ct_type'], $ct['ct_status'], $ct['ct_group'], $ct['ct_sees'], (int) $ct['ct_created_by']), array('Conducting', 'Confirmed', '1', NULL, $uid),
    'teacher row: Conducting, Confirmed, group 1, Sees = default (own side), by the system user');
  t_eq($n("select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t and ct_type = 'Training'", array(':c' => $cid(1), ':t' => $t2)), 1, 'a trainee row is Training');
  t_eq($n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $cid(4), ':t' => $t1)), 1, 'C4 teacher on the old course');
  t_eq($n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $new, ':t' => $t2)), 1, 'C4b teacher on the new course');
  t_eq($n("select count(*) from dh_log where l_module = 'Course-Teacher' and l_identifier = :i and l_user = :u and l_msg like 'Added from DhammaReg course data%'",
    array(':i' => $ct['ct_id'], ':u' => $uid)), 1, 'each teacher row has its Course-Teacher log line');
  // Running again changes nothing.
  $mid = $count();
  $again = dh_dregc_run($courses['courses'], $tr['rows'], array('centre' => $S, 'sites' => $sites, 'apply' => TRUE, 'batch' => 'dregc-20991231-000003', 'uid' => $uid));
  t_eq(array($again['apps_moved'], $again['apps_split'], $again['teachers_added'], $again['courses']['done']), array(0, 0, 0, 2), 'a second run: nothing new (2 courses already done)');
  t_eq($count(), $mid, 'and writes nothing');

  // --- Undo
  $staff = $uid == 1 ? 2 : 1;
  $d = dh_dregc_undo($batch, FALSE, $uid);
  t_eq($d['log_rows'], array('dh_course_centre' => 2, 'dh_course_split' => 1, 'dh_course_teacher' => 4), 'undo dry run: the log rows it would reverse');
  t_eq($count(), $mid, 'the undo dry run writes nothing');
  $u = dh_dregc_undo($batch, TRUE, $uid);
  t_eq(array($u['teachers_deleted'], $u['teachers_kept'], $u['splits_undone'], $u['moves_undone'], $u['kept']), array(4, 0, 1, 2, 0), 'undo counts');
  t_eq($count(), $before, 'every table is back to its count before the apply');
  t_eq($n('select count(*) from dh_course where c_id in (:c) and c_center = :s', array(':c' => array($cid(1), $cid(4)), ':s' => $S)), 2, 'K1 and K4 are back at Thali');
  t_eq(array($apps($cid(4), 'M'), $apps($cid(4), 'F')), array(2, 3), 'K4 has its men and women again');
  t_eq($n('select count(*) from dh_applicant where a_course in (:c) and a_center <> :s', array(':c' => array($cid(1), $cid(4)), ':s' => $S)), 0, 'all their applications are at Thali');
  t_eq($n('select count(*) from dh_student_course where sc_course in (:c) and sc_center = :s', array(':c' => array($cid(1), $cid(4)), ':s' => $S)), 8, 'and their student course rows');
  t_eq($n('select ar_center from dh_applicant_reviews where ar_applicant = :a', array(':a' => $k1app)), $S, 'the review is back at Thali');
  t_eq($n("select sum(cs_count) from dh_course_stat where cs_course = :c", array(':c' => $cid(4))), 5, 'K4 statistics count all 5 again');
  t_eq($n('select count(*) from dh_import_log where il_batch = :b', array(':b' => $batch)), 0, 'the batch log is empty');

  // Staff work is kept: a teacher row the centre changed, and a course the centre moved again.
  $b2 = 'dregc-20991231-000004';
  dh_dregc_run($courses['courses'], $tr['rows'], array('centre' => $S, 'sites' => $sites, 'apply' => TRUE, 'batch' => $b2, 'uid' => $uid));
  db_update('dh_course_teacher')->fields(array('ct_sees' => 'B', 'ct_updated_by' => $staff, 'ct_updated' => date('Y-m-d H:i:s')))
    ->condition('ct_course', $cid(1))->condition('ct_teacher', $t1)->execute();
  db_update('dh_course')->fields(array('c_center' => $A))->condition('c_id', $cid(1))->execute();
  $u2 = dh_dregc_undo($b2, TRUE, $uid);
  t_eq(array($u2['teachers_kept'], $u2['kept']), array(1, 1), 'undo keeps the teacher row staff changed, and the course staff moved again');
  t_eq($n('select c_center from dh_course where c_id = :c', array(':c' => $cid(1))), $A, 'that course stays where staff put it');
});

t_done();
