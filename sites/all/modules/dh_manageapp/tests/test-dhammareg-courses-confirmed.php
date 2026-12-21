<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-courses.inc';
echo "DhammaReg course data: teachers the owner confirmed (code only / not in DIPI)\n";
// Made-up data only. Made-up location code: the real Thali import on this machine has THA courses on real dates.
$GLOBALS['dreg_location'] = 'ZZQ';
function t_no_mail($type, $a_id, $event) { t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$id = function ($n) use ($tag) { return "ZZQ$tag$n"; };
$uid = dh_system_uid();
$n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };

// Three old courses: K1 at Nilaya (moves), K2 at Thali (stays), K4 men at Nilaya + women at Aranya (split by gender).
$K = array(1 => array('10day', '2012-01-02', '2012-01-13'), 2 => array('10day', '2012-02-02', '2012-02-13'), 4 => array('10day', '2012-04-02', '2012-04-13'));
$key = function ($k) use ($K) { return 'ZZQ|' . implode('|', $K[$k]); };
$people = array(); $enr = array(); $p = 0;
foreach (array(1 => 'MF', 2 => 'M', 4 => 'MMFF') as $k => $genders)
  foreach (str_split($genders) as $g)
  {
    $p++;
    $people[] = dreg_student($id($p), array('Gender' => $g, 'LastName' => "Q$k$g$tag"));
    $enr[] = dreg_enroll($id($p), $K[$k][0], $K[$k][1], $K[$k][2], 'Completed', array('Gender' => $g));
  }
$st = dh_dreg_read_students(dreg_write_csv("$dir/s.csv", dreg_student_head(), $people));
$sel = dh_dreg_select(dh_dreg_read_enrollments(dreg_write_csv("$dir/e.csv", dreg_enroll_head(), $enr)), $st['people']);
$crow = function ($cid, $k, $site, $m, $f) use ($K) {
  return array($cid, 'ZZQ', $K[$k][0], $K[$k][1], $K[$k][2], $site, 0, 0, $m, 0, $f, 0, 0, 0, 0, 0, 0, 0);
};
$cfile = dreg_write_csv("$dir/c.csv", dh_dregc_course_columns(), array(
  $crow("C1$tag", 1, 'Zz Nilaya', 1, 1), $crow("C2$tag", 2, 'Zz Thali', 1, 0), $crow("C4$tag", 4, 'Zz Nilaya', 2, 0), $crow("C4b$tag", 4, 'Zz Aranya', 0, 2)));
$trow = function ($cid, $tid, $f, $l, $role = 'Conducting') { return array('ZZQ', $cid, $role, $tid, $f, $l); };
$conf_head = array('TeacherId', 'FirstName', 'LastName', 'DipiTeacherId');

t_in_txn(function () use ($st, $sel, $uid, $tag, $key, $cfile, $dir, $trow, $n, $conf_head) {
  $S = t_make_centre(); $N = t_make_centre(); $A = t_make_centre();
  $sites = array('Zz Thali' => $S, 'Zz Nilaya' => $N, 'Zz Aranya' => $A);
  $imp = dh_dreg_import($sel, $st['people'], array('centre' => $S, 'apply' => TRUE, 'batch' => 'dreg-20991231-000041', 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq($imp['stopped'], '', 'the made-up courses were imported');
  $cid = function ($k) use ($key) { return dh_dreg_logged('dh_course', $key($k)); };
  $mk = function ($f, $l, $code, $g = 'M') {
    return (int) db_insert('dh_teacher')->fields(array('t_f_name' => $f, 't_l_name' => $l, 't_code' => $code, 't_gender' => $g, 't_status' => 'Active',
      't_created_by' => 0, 't_updated_by' => 0))->execute();
  };
  $t1 = $mk("Zzqone$tag", 'Teacher', "ZQ1$tag");          // matched by name + code
  $t3 = $mk("Zzqthree$tag", 'Teacher', "ZQ3$tag");        // the sheet spells the name differently: code only
  $t6 = $mk("Zzqsix$tag", 'Teacher', "ZQ6$tag", 'F');     // the sheet has a code DIPI does not know and another name: not found
  $t7 = $mk("Zzqseven$tag", 'Teacher', "ZQ7$tag");        // code only, and the owner has not confirmed it yet
  $tfile = dreg_write_csv("$dir/t.csv", dh_dregc_teacher_columns(), array(
    $trow("C1$tag", "ZQ1$tag", "Zzqone$tag", 'Teacher'),
    $trow("C1$tag", "ZQ1$tag", "Zzqwife$tag", 'Teacher'),            // code of t1, another first name; confirmed as t1, who is already on C1
    $trow("C2$tag", "ZQ3$tag", "Zzqthre$tag", 'Teachr'),             // code only, confirmed as t3
    $trow("C2$tag", "ZQ1$tag", "Zzqwife$tag", 'Teacher', 'Training'), // confirmed as t1: added to C2 as Training
    $trow("C4b$tag", "zq.m$tag", 'Nobody', 'Here'),                   // not found, confirmed as t6: goes to the new (split) course
    $trow("C2$tag", "ZQ7$tag", "Zzqsevn$tag", 'Teacher'),            // code only, not confirmed: still not added
  ));
  $tr = dh_dregc_read_teachers($tfile);

  // --- Reading the owner's file
  $good = dreg_write_csv("$dir/ok.csv", $conf_head, array(
    array("ZQ3$tag", "Zzqthre$tag", 'Teachr', $t3), array("ZQ1$tag", "Zzq Wife$tag", 'teacher', $t1), array("zq.m$tag", 'Nobody', 'Here', $t6),
    array("ZQ8$tag", 'Unused', 'Person', $t3)));
  $conf = dh_dregc_read_confirmed($good);
  t_eq(count($conf), 4, 'the confirmed file: 4 teachers');
  t_eq($conf[dh_dregc_confirmed_key("zq3$tag ", "ZZQ-THRE$tag", 'teachr')], $t3, 'the key is the DhammaReg code + name; case, spaces and signs do not matter');
  $refused = function ($rows, $head = NULL) use ($dir, $conf_head) {
    $f = dreg_write_csv("$dir/bad" . mt_rand() . '.csv', $head ? $head : $conf_head, $rows);
    try { dh_dregc_read_confirmed($f); } catch (Exception $e) { return $e->getMessage(); }
    return '';
  };
  $gone = 1 + $n('select max(t_id) from dh_teacher');
  t_ok(strpos($refused(array(array("ZQ3$tag", 'A', 'B', $gone))), "teacher $gone") !== FALSE, 'a DIPI teacher id that does not exist is refused, naming the id');
  t_ok($refused(array(array("ZQ3$tag", 'A', 'B', 'x12'))) !== '', 'a DIPI teacher id that is not a number is refused');
  t_ok($refused(array(array("ZQ3$tag", 'A', 'B', $t3), array("zq3$tag", 'a', 'b', $t1))) !== '', 'the same DhammaReg teacher given two DIPI ids is refused');
  t_eq($refused(array(array("ZQ3$tag", 'A', 'B', $t3), array("ZQ3$tag", 'A', 'B', $t3))), '', 'the same line twice is fine');
  t_ok(strpos($refused(array(array("ZQ3$tag", 'A', 'B')), array('TeacherId', 'FirstName', 'LastName')), 'DipiTeacherId') !== FALSE,
    'a file without the needed columns is refused, naming a missing column');

  // --- Matching
  $idx = dh_dregc_teacher_index();
  $m = function ($tid, $f, $l, $c) use ($idx) { return dh_dregc_match(array('TeacherId' => $tid, 'FirstName' => $f, 'LastName' => $l), $idx, $c); };
  t_eq($m("ZQ3$tag", "Zzqthre$tag", 'Teachr', array()), array('how' => 'code_only', 't_id' => $t3), 'without the owner\'s file: code only, as before');
  t_eq($m("ZQ3$tag", "Zzqthre$tag", 'Teachr', $conf), array('how' => 'confirmed', 't_id' => $t3), 'code only, confirmed by the owner: added');
  t_eq($m("zq.m$tag", 'Nobody', 'Here', $conf), array('how' => 'confirmed', 't_id' => $t6), 'not found, confirmed by the owner with a DIPI id: added');
  t_eq($m("ZQ7$tag", "Zzqsevn$tag", 'Teacher', $conf), array('how' => 'code_only', 't_id' => $t7), 'code only and not in the owner\'s file: still not added');
  $over = array(dh_dregc_confirmed_key("ZQ1$tag", "Zzqone$tag", 'Teacher') => $t3);
  t_eq($m("ZQ1$tag", "Zzqone$tag", 'Teacher', $over), array('how' => 'name+code', 't_id' => $t1), 'a teacher matched by name keeps that match: the owner\'s file only fills gaps');

  // --- Placing the courses first, without the owner's file (as on 20-21 Dec)
  $courses = dh_dregc_read_courses($cfile);
  $o = array('centre' => $S, 'sites' => $sites, 'uid' => $uid);
  $first = dh_dregc_run($courses['courses'], $tr['rows'], $o + array('apply' => TRUE, 'batch' => 'dregc-20991231-000041'));
  t_eq(array($first['apps_moved'], $first['apps_split'], $first['teachers_added'], $first['courses']['split']), array(4, 2, 1, 1),
    'first run: K1 + K4 men moved, K4 women split off, only the name match added');
  $new = $n("select il_row from dh_import_log where il_batch = 'dregc-20991231-000041' and il_table = 'dh_course_split'");
  t_ok($new > 0, 'K4 has its new (women) course');

  // --- The owner's teachers: dry run writes nothing
  $tables = array('dh_course', 'dh_applicant', 'dh_course_teacher', 'dh_import_log', 'dh_log');
  $count = function () use ($tables, $n) { $c = array(); foreach ($tables as $t) $c[$t] = $n("select count(*) from $t"); return $c; };
  $before = $count();
  $dry = dh_dregc_run($courses['courses'], $tr['rows'], $o + array('apply' => FALSE, 'batch' => 'dregc-20991231-000042', 'confirmed' => $conf));
  t_eq($count(), $before, 'the dry run with the owner\'s file writes nothing');
  t_eq(array($dry['teachers_added'], $dry['teachers_existing']), array(3, 1), 'dry run: 3 teacher rows to add, 1 already there');
  t_eq($dry['teacher_how'], array('name+code' => 1, 'confirmed' => 3), 'matched by: name+code 1 (already there), confirmed 3');
  t_eq(isset($dry['teacher_skipped']['duplicate']) ? $dry['teacher_skipped']['duplicate'] : 0, 1, 'the confirmed teacher who is already on C1 by name is not added twice');
  t_eq($dry['teacher_skipped']['code_only'], 1, 'the teacher the owner did not confirm stays out');
  t_eq($dry['confirmed_unused'], array("ZQ8$tag"), 'a line of the owner\'s file that matches no sheet teacher is reported (DhammaReg code only, no name)');
  t_eq(array($dry['apps_moved'], $dry['apps_split'], $dry['courses']['done']), array(0, 0, 2), 'the courses are already placed: nothing moves again');

  // --- Apply
  $sum = dh_dregc_run($courses['courses'], $tr['rows'], $o + array('apply' => TRUE, 'batch' => 'dregc-20991231-000042', 'confirmed' => $conf));
  t_eq(array($sum['teachers_added'], $sum['teachers_existing']), array(3, 1), 'apply: the same counts as the dry run');
  $has = function ($c, $t, $type = 'Conducting') use ($n) {
    return $n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t and ct_type = :y', array(':c' => $c, ':t' => $t, ':y' => $type));
  };
  t_eq(array($has($cid(2), $t3), $has($cid(2), $t1, 'Training'), $has($new, $t6)), array(1, 1, 1), 'added: t3 on C2, t1 on C2 as Training, t6 on the new K4 course');
  t_eq($n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $cid(1), ':t' => $t1)), 1, 't1 is on C1 once');
  t_eq($has($cid(2), $t7), 0, 'the teacher the owner did not confirm is not added');
  $ct = db_query('select * from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $cid(2), ':t' => $t3))->fetchAssoc();
  t_eq(array($ct['ct_status'], $ct['ct_group'], $ct['ct_sees'], (int) $ct['ct_created_by']), array('Confirmed', '1', NULL, $uid), 'the row: Confirmed, group 1, Sees default, by the system user');
  t_eq($n("select count(*) from dh_log where l_module = 'Course-Teacher' and l_identifier = :i and l_msg like '%checked by the owner%'", array(':i' => $ct['ct_id'])), 1,
    'its Course-Teacher log line says the owner checked it');
  t_eq($n("select count(*) from dh_log where l_module = 'Course-Teacher' and l_msg like '%checked by the owner%' and l_msg like '%Batch dregc-20991231-000041%'"), 0,
    'the first run\'s name match does not carry that note');
  $again = dh_dregc_run($courses['courses'], $tr['rows'], $o + array('apply' => TRUE, 'batch' => 'dregc-20991231-000043', 'confirmed' => $conf));
  t_eq(array($again['teachers_added'], $again['teachers_existing']), array(0, 4), 'a second run adds nothing');

  // --- Undo of the owner's batch: only its 3 teacher rows go
  $u = dh_dregc_undo('dregc-20991231-000042', TRUE, $uid);
  t_eq(array($u['teachers_deleted'], $u['teachers_kept'], $u['splits_undone'], $u['moves_undone']), array(3, 0, 0, 0), 'undo: 3 teacher rows deleted, courses stay placed');
  t_eq(array($has($cid(2), $t3), $has($new, $t6), $has($cid(1), $t1)), array(0, 0, 1), 'the owner\'s rows are gone; the first run\'s teacher stays');
  t_eq($n('select c_center from dh_course where c_id = :c', array(':c' => $cid(1))), $N, 'K1 is still at Nilaya');
});
t_done();
