<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-courses.inc';
echo "DhammaReg course data: courses at two centres placed by each person's CourseId\n";
$GLOBALS['dreg_location'] = 'ZZQ';
function t_no_mail($type, $a_id, $event) { t_ok(FALSE, 'a letter was about to be sent'); return array('email_res_id' => 'test'); }
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$id = function ($n) use ($tag) { return "ZQC$tag$n"; };
$uid = dh_system_uid();
$n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };

// The revised enrollment file: no header row, CourseId as the 2nd column (26 columns).
$cid_row = function ($cid, $e) { return array_merge(array($e[0], $cid), array_slice($e, 1)); };
$write_plain = function ($path, $rows) {
  $q = function ($v) { return '"' . str_replace('"', '""', $v) . '"'; };
  $s = "\xEF\xBB\xBF";
  foreach ($rows as $r) $s .= implode(',', array_map($q, $r)) . "\r\n";
  file_put_contents($path, $s);
  return $path;
};

// --- CourseId as written: spaces trimmed, leading zeros of a number dropped ("0001" in one file is 1 in the other)
t_eq(array(dh_dregc_cid(' C1a '), dh_dregc_cid('0042'), dh_dregc_cid('0'), dh_dregc_cid('N09APR7D')), array('C1a', '42', '0', 'N09APR7D'), 'CourseId compare form');

// Seven old courses that each ran at two centres on the same dates (the course sheet alone cannot place their people).
$K = array(1 => array('10day', '2012-01-02', '2012-01-13'), 2 => array('10day', '2012-02-02', '2012-02-13'), 3 => array('3DayOld', '2012-03-03', '2012-03-06'),
  4 => array('3DayOld', '2012-04-03', '2012-04-06'), 5 => array('3DayOld', '2012-05-03', '2012-05-06'), 6 => array('10day', '2012-06-02', '2012-06-13'),
  7 => array('3DayOld', '2012-07-03', '2012-07-06'));
$key = function ($k) use ($K) { return 'ZZQ|' . implode('|', $K[$k]); };
// person => course, gender, CourseId in the new file ('' = not in the new file)
$P = array(1 => array(1, 'M', 'C1a'), 2 => array(1, 'M', 'C1a'), 3 => array(1, 'F', 'C1a'), 4 => array(1, 'M', 'C1n'),       // W1: 3 at Aranya, 1 at Nilaya
  5 => array(2, 'M', 'C2t'), 6 => array(2, 'F', 'C2t'), 7 => array(2, 'F', 'C2n'),                                            // W2: 2 at Thali (here), 1 at Nilaya
  8 => array(3, 'M', 'C3a'), 9 => array(3, 'M', ''),                                                                           // W3: one person not in the file
  10 => array(4, 'M', 'C4a'), 11 => array(4, 'M', 'C4n'),                                                                      // W4: person 10 also has a 2nd row at C4n
  12 => array(5, 'M', 'C9x'), 13 => array(5, 'M', 'C5n'),                                                                      // W5: a CourseId of another course
  14 => array(6, 'M', '0042'), 15 => array(6, 'M', '42'),                                                                      // W6: both at Aranya (sheet id 42)
  16 => array(7, 'M', 'C7a'), 17 => array(7, 'M', 'C7n'));                                                                     // W7: one each: a tie
$people = array(); $enr = array(); $rev = array();
foreach ($P as $p => $x)
{
  list($k, $g, $c) = $x;
  $people[] = dreg_student($id($p), array('Gender' => $g, 'LastName' => "W$k$g$tag"));
  $e = dreg_enroll($id($p), $K[$k][0], $K[$k][1], $K[$k][2], 'Completed', array('Gender' => $g));
  $enr[] = $e;
  if ($c !== '') $rev[] = $cid_row($c, $e);
}
$rev[] = $cid_row('C4n', dreg_enroll($id(10), $K[4][0], $K[4][1], $K[4][2], 'Completed'));           // person 10: a 2nd Completed row, other CourseId, in W4
$rev[] = $cid_row('C1n', dreg_enroll($id(2), $K[1][0], $K[1][1], $K[1][2], 'Left early'));           // person 2: Completed at C1a wins over Left early at C1n (as the import chose)
$rev[] = $cid_row('C1n', dreg_enroll($id(1), $K[1][0], $K[1][1], $K[1][2], 'No-Show'));             // a no-show row is not looked at
$st = dh_dreg_read_students(dreg_write_csv("$dir/s.csv", dreg_student_head(), $people));
$sel = dh_dreg_select(dh_dreg_read_enrollments(dreg_write_csv("$dir/e.csv", dreg_enroll_head(), $enr)), $st['people']);
$revfile = $write_plain("$dir/rev.csv", $rev);

// --- Reading the revised enrollment file
$ri = dh_dregc_read_enrollment_ids($revfile);
t_eq($ri['ids']["{$id(1)}|" . $key(1)], 'C1a', 'each person in each course gets the CourseId of their row');
t_eq($ri['ids']["{$id(14)}|" . $key(6)], '42', 'a CourseId with leading zeros is read in compare form');
t_ok($ri['ids']["{$id(10)}|" . $key(4)] === FALSE, 'a person with two Completed rows under different CourseIds in one course is marked (FALSE): never guessed');
t_eq($ri['ids']["{$id(2)}|" . $key(1)], 'C1a', 'a Completed row wins over a Left early row, as in the import');
t_eq(array($ri['rows'], $ri['ambiguous']), array(18, 1), 'rows read (Completed + Left early only; the no-show row is not counted) and people with two CourseIds');
t_ok(!isset($ri['ids']["{$id(9)}|" . $key(3)]), 'a person not in the file has no CourseId');
$withhead = $write_plain("$dir/rev-h.csv", array_merge(array($cid_row('CourseId', dreg_enroll_head())), $rev));
t_eq(dh_dregc_read_enrollment_ids($withhead)['rows'], 18, 'a header row, if there is one, is skipped');
$err = '';
try { dh_dregc_read_enrollment_ids(dreg_write_csv("$dir/old.csv", dreg_enroll_head(), $enr)); } catch (Exception $ex) { $err = $ex->getMessage(); }
t_ok(strpos($err, 'CourseId') !== FALSE, 'the old enrollment file (no CourseId column) is refused, saying why');

// The course sheet: each course twice, at two centres. Totals put men (or women) at both, so the sheet alone says wait.
$crow = function ($cid, $k, $site, $m, $f) use ($K) { return array($cid, 'ZZQ', $K[$k][0], $K[$k][1], $K[$k][2], $site, 0, 0, $m, 0, $f, 0, 0, 0, 0, 0, 0, 0); };
$cfile = dreg_write_csv("$dir/c.csv", dh_dregc_course_columns(), array(
  $crow('C1a', 1, 'Zz Aranya', 2, 1), $crow('C1n', 1, 'Zz Nilaya', 1, 0),
  $crow('C2t', 2, 'Zz Thali', 1, 1), $crow('C2n', 2, 'Zz Nilaya', 0, 1),
  $crow('C3a', 3, 'Zz Aranya', 1, 0), $crow('C3n', 3, 'Zz Nilaya', 1, 0),
  $crow('C4a', 4, 'Zz Aranya', 1, 0), $crow('C4n', 4, 'Zz Nilaya', 1, 0),
  $crow('C5a', 5, 'Zz Aranya', 1, 0), $crow('C5n', 5, 'Zz Nilaya', 1, 0),
  $crow('42', 6, 'Zz Aranya', 1, 0), $crow('43', 6, 'Zz Nilaya', 1, 0),
  $crow('C7a', 7, 'Zz Aranya', 1, 0), $crow('C7n', 7, 'Zz Nilaya', 1, 0),
));

// --- The decision by person (no database): persons = application => CourseId (FALSE = two CourseIds, NULL = not in the file)
$sc = function ($cid, $site, $m, $f) { return array_merge(array_fill_keys(dh_dregc_totals(), 0), array('CourseId' => $cid, 'CourseSite' => $site, 'OM_Sit_Total' => $m, 'OF_Sit_Total' => $f)); };
$ds = array('X' => 1, 'Y' => 2, 'Z' => 3);
$g2 = array($sc('a', 'Y', 2, 1), $sc('b', 'Z', 1, 0));
$dp = function ($group, $persons) use ($ds) { return dh_dregc_decide_by_person($group, $ds, 1, $persons); };
$d = $dp($g2, array(11 => 'a', 12 => 'a', 13 => 'a', 14 => 'b'));
t_eq(array($d['decided'], $d['to'], $d['split_to'], $d['split_apps'], $d['split_by'], $d['targets']), array('split', 2, 3, array(14), 'courseid', array('a' => 'orig', 'b' => 'new')),
  'people at two centres: the centre with more people keeps the course, the others go to a new course at their centre');
$d = $dp(array($sc('a', 'X', 2, 1), $sc('b', 'Z', 1, 0)), array(11 => 'a', 12 => 'b', 13 => 'b', 14 => 'b'));
t_eq(array($d['decided'], $d['to'], $d['split_to'], $d['split_apps']), array('split', 3, 1, array(11)), 'the bigger part wins even when the smaller one is at the course\'s own centre');
$d = $dp($g2, array(11 => 'a', 12 => 'b'));
t_eq(array($d['decided'], $d['to'], $d['split_to'], $d['split_apps']), array('split', 2, 3, array(12)), 'a tie: the lower centre number keeps the course (fixed, never random)');
$d = dh_dregc_decide_by_person(array($sc('a', 'Y', 1, 0), $sc('b', 'Z', 1, 0)), $ds, 3, array(11 => 'a', 12 => 'b'));
t_eq(array($d['to'], $d['split_to'], $d['split_apps']), array(3, 2, array(11)), 'a tie with one part at the course\'s own centre (here the higher number): that part keeps the course');
$d = $dp($g2, array(11 => 'a', 12 => 'a'));
t_eq(array($d['decided'], $d['to'], $d['targets']), array('move', 2, array('a' => 'orig')), 'everybody at one centre: move there; the empty twin gets no teachers');
$d = $dp(array($sc('a', 'X', 1, 0), $sc('b', 'Z', 1, 0)), array(11 => 'a'));
t_eq(array($d['decided'], $d['to']), array('stay', 1), 'everybody at the course\'s own centre: stays');
t_eq(array_intersect_key($dp($g2, array(11 => 'a', 12 => NULL)), array_flip(array('decided', 'wait_why'))), array('decided' => 'wait', 'wait_why' => 'no CourseId for 1 person'), 'a person without a CourseId: waits');
t_eq($dp($g2, array(11 => 'a', 12 => FALSE))['wait_why'], 'two CourseIds for 1 person', 'a person with two CourseIds: waits');
t_eq($dp($g2, array(11 => 'a', 12 => 'q'))['wait_why'], 'a CourseId of another course for 1 person', 'a CourseId that is not this course\'s: waits');
t_eq($dp(array($sc('a', 'X', 1, 0), $sc('b', 'Y', 1, 0), $sc('c', 'Z', 1, 0)), array(11 => 'a', 12 => 'b', 13 => 'c'))['wait_why'], 'people at 3 centres', 'people at three centres: waits');
t_eq($dp($g2, array())['wait_why'], 'nobody in the course', 'a course with nobody in it: waits');

$trow = function ($cid, $tid, $f, $l) { return array('ZZQ', $cid, 'Conducting', $tid, $f, $l); };

t_in_txn(function () use ($st, $sel, $uid, $tag, $id, $key, $cfile, $revfile, $dir, $trow, $n, $ri) {
  $S = t_make_centre(); $N = t_make_centre(); $A = t_make_centre();
  t_ok($S < $N && $N < $A, 'made-up centres: Thali < Nilaya < Aranya');
  $sites = array('Zz Thali' => $S, 'Zz Nilaya' => $N, 'Zz Aranya' => $A);
  $imp = dh_dreg_import($sel, $st['people'], array('centre' => $S, 'apply' => TRUE, 'batch' => 'dreg-20991231-000041', 'uid' => $uid, 'mail_fn' => 't_no_mail'));
  t_eq($imp['stopped'], '', 'the made-up courses were imported');
  $cid = function ($k) use ($key) { return dh_dreg_logged('dh_course', $key($k)); };
  $app = function ($p, $k) use ($id, $key) { return dh_dreg_logged('dh_applicant', $id($p) . '|' . $key($k)); };
  $centre = function ($c) use ($n) { return $n('select c_center from dh_course where c_id = :c', array(':c' => $c)); };
  $count_in = function ($c) use ($n) { return $n('select count(*) from dh_applicant where a_course = :c', array(':c' => $c)); };
  $p4 = $app(4, 1);
  db_insert('dh_applicant_reviews')->fields(array('ar_applicant' => $p4, 'ar_review' => 'zzq note', 'ar_user' => $uid, 'ar_created' => date('Y-m-d H:i:s'), 'ar_center' => $S))->execute();
  $courses = dh_dregc_read_courses($cfile)['courses'];

  // Without the new file: all seven still wait (as before).
  $plain = dh_dregc_plan($courses, array('centre' => $S, 'sites' => $sites));
  t_eq(count(array_filter($plain['items'], function ($it) { return $it['decided'] === 'wait'; })), 7, 'without the CourseId file the seven courses wait, as before');

  // With it.
  $plan = dh_dregc_plan($courses, array('centre' => $S, 'sites' => $sites, 'cids' => $ri['ids']));
  $by = array(); foreach ($plan['items'] as $it) $by[$it['c_id']] = $it;
  $pick = function ($c) use ($by) { $it = $by[$c]; return array($it['decided'], $it['to'], $it['split_to'], $it['split_apps']); };
  t_eq($pick($cid(1)), array('split', $A, $N, array($app(4, 1))), 'W1: 3 at Aranya, 1 at Nilaya: the course goes to Aranya, the Nilaya person to a new course at Nilaya');
  t_eq($pick($cid(2)), array('split', $S, $N, array($app(7, 2))), 'W2: 2 at Thali, 1 at Nilaya: the course stays, the Nilaya person to a new course');
  t_eq(array($by[$cid(3)]['decided'], $by[$cid(3)]['wait_why']), array('wait', 'no CourseId for 1 person'), 'W3: a person not in the file: waits');
  t_eq($by[$cid(4)]['wait_why'], 'two CourseIds for 1 person', 'W4: a person with two CourseIds: waits');
  t_eq($by[$cid(5)]['wait_why'], 'a CourseId of another course for 1 person', 'W5: a CourseId of another course: waits');
  t_eq(array($by[$cid(6)]['decided'], $by[$cid(6)]['to'], $by[$cid(6)]['targets']), array('move', $A, array('42' => 'orig')), 'W6: both at Aranya ("0042" = 42): move there');
  t_eq($pick($cid(7)), array('split', $N, $A, array($app(16, 7))), 'W7: one at each: a tie, the lower centre number keeps it');
  t_eq($by[$cid(1)]['targets'], array('C1a' => 'orig', 'C1n' => 'new'), 'W1: the Aranya sheet course is the old DIPI course, the Nilaya one the new course');

  $tfile = dreg_write_csv("$dir/t.csv", dh_dregc_teacher_columns(), array());
  $mk = function ($f, $code) use ($tag) {
    return (int) db_insert('dh_teacher')->fields(array('t_f_name' => $f, 't_l_name' => 'Teacher', 't_code' => $code, 't_gender' => 'M', 't_status' => 'Active',
      't_created_by' => 0, 't_updated_by' => 0))->execute();
  };
  $t1 = $mk("Zzqcone$tag", "ZC1$tag"); $t2 = $mk("Zzqctwo$tag", "ZC2$tag");
  $tr = dh_dregc_read_teachers(dreg_write_csv("$dir/t.csv", dh_dregc_teacher_columns(), array(
    $trow('C1a', "ZC1$tag", "Zzqcone$tag", 'Teacher'), $trow('C1n', "ZC2$tag", "Zzqctwo$tag", 'Teacher'), $trow('C2n', "ZC1$tag", "Zzqcone$tag", 'Teacher'),
    $trow('43', "ZC2$tag", "Zzqctwo$tag", 'Teacher'), $trow('C3a', "ZC1$tag", "Zzqcone$tag", 'Teacher'))))['rows'];

  // --- Dry run
  $tables = array('dh_course', 'dh_course_stat', 'dh_applicant', 'dh_applicant_reviews', 'dh_student_course', 'dh_course_teacher', 'dh_import_log', 'dh_log');
  $crl = function () use ($n) { return $n('select ifnull(max(crl_id), 0) from dh_course_log'); };
  $count = function () use ($tables, $n) { $o = array(); foreach ($tables as $t) $o[$t] = $n("select count(*) from $t"); return $o; };
  $before = $count(); $crl0 = $crl();
  $opts = array('centre' => $S, 'sites' => $sites, 'cids' => $ri['ids'], 'uid' => $uid);
  $dry = dh_dregc_run($courses, $tr, $opts + array('apply' => FALSE, 'batch' => 'dregc-20991231-000011'));
  t_eq($count(), $before, 'the dry run writes nothing');
  t_eq($crl(), $crl0, 'and no Change Log row');
  t_eq(array($dry['courses']['split'], $dry['split_by_courseid'], $dry['courses']['move'], $dry['courses']['wait']), array(3, 3, 1, 3), 'dry run: 3 split by CourseId, 1 moved, 3 still wait');
  t_eq(array($dry['apps_moved'], $dry['apps_split'], $dry['teachers_added']), array(6, 3, 3), 'dry run: applications moved with their course (W1 3, W6 2, W7 1), to new courses (3), teacher rows (3)');
  t_eq(array($dry['teacher_skipped']['twin_empty'], $dry['teacher_skipped']['course_waits']), array(1, 1), 'the empty twin and the waiting course get no teachers');
  t_ok(in_array($cid(3) . ' ' . $key(3) . ' (no CourseId for 1 person)', $dry['wait_list'], TRUE), 'the wait list says why a course still waits');

  // A plan that no longer fits the course (an application in its list is in another course now): refused, nothing written.
  $stale = $by[$cid(1)];
  $stale['split_apps'][] = $app(7, 2);
  $err = '';
  try { dh_dregc_apply_item($stale, 'dregc-20991231-000019', $uid); } catch (Exception $ex) { $err = $ex->getMessage(); }
  t_ok(strpos($err, 'changed since the plan') !== FALSE, 'a split whose list no longer fits the course is refused');
  t_eq(array($count(), $crl()), array($before, $crl0), 'and writes nothing');

  // --- Apply
  $batch = 'dregc-20991231-000012';
  $sum = dh_dregc_run($courses, $tr, $opts + array('apply' => TRUE, 'batch' => $batch));
  t_eq(array($sum['apps_moved'], $sum['apps_split'], $sum['teachers_added']), array(6, 3, 3), 'apply: the same counts as the dry run');
  $new1 = $n("select il_row from dh_import_log where il_batch = :b and il_table = 'dh_course_split' and il_key = :k", array(':b' => $batch, ':k' => $cid(1) . ":P:$S>$N"));
  $new2 = $n("select il_row from dh_import_log where il_batch = :b and il_table = 'dh_course_split' and il_key = :k", array(':b' => $batch, ':k' => $cid(2) . ":P:$S>$N"));
  t_ok($new1 > 0 && $new2 > 0, 'each split is logged as course:P:from>to (P = by person)');
  t_eq(array($centre($cid(1)), $count_in($cid(1)), $centre($new1), $count_in($new1)), array($A, 3, $N, 1), 'W1: the old course at Aranya with 3, the new one at Nilaya with 1');
  t_eq($n('select a_course from dh_applicant where a_id = :a', array(':a' => $p4)), $new1, 'W1: the Nilaya person is in the new course');
  t_eq($n('select count(*) from dh_applicant where a_course = :c and a_center <> :ce', array(':c' => $cid(1), ':ce' => $A)) + $n('select count(*) from dh_applicant where a_course = :c and a_center <> :ce', array(':c' => $new1, ':ce' => $N)), 0,
    'every application is at its course\'s centre');
  t_eq($n('select sc_course from dh_student_course where sc_applicant = :a', array(':a' => $p4)), $new1, 'the student course row went with the person');
  t_eq($n('select sc_center from dh_student_course where sc_applicant = :a', array(':a' => $p4)), $N, '... and is at Nilaya');
  t_eq($n('select ar_center from dh_applicant_reviews where ar_applicant = :a', array(':a' => $p4)), $N, 'the review went with the person');
  t_eq(array($n('select sum(cs_count) from dh_course_stat where cs_course = :c', array(':c' => $cid(1))), $n('select sum(cs_count) from dh_course_stat where cs_course = :c', array(':c' => $new1))), array(3, 1), 'course statistics of both');
  t_eq(array($centre($cid(2)), $count_in($cid(2)), $centre($new2), $count_in($new2)), array($S, 2, $N, 1), 'W2: the old course stays at Thali with 2, the new one at Nilaya with 1');
  t_eq(array($centre($cid(6)), $count_in($cid(6))), array($A, 2), 'W6: moved to Aranya');
  t_eq(array($centre($cid(3)), $centre($cid(4)), $centre($cid(5))), array($S, $S, $S), 'W3-W5 still wait at Thali');
  t_eq($n("select count(*) from dh_course_log where crl_course = :c and crl_field = 'dhammareg' and crl_new like '%CourseId%'", array(':c' => $cid(1))), 1, 'a note on the old course says it was split by CourseId');
  t_eq($n("select count(*) from dh_course_log where crl_course = :c and crl_field = 'dhammareg'", array(':c' => $new1)), 1, 'and on the new course');
  t_eq(array($n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $cid(1), ':t' => $t1)),
    $n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $new1, ':t' => $t2)),
    $n('select count(*) from dh_course_teacher where ct_course = :c and ct_teacher = :t', array(':c' => $new2, ':t' => $t1))), array(1, 1, 1),
    'each teacher is on the part of the course their CourseId says');

  // Running again changes nothing; the plan still sees the same split.
  $mid = $count();
  $again = dh_dregc_run($courses, $tr, $opts + array('apply' => TRUE, 'batch' => 'dregc-20991231-000013'));
  t_eq(array($again['courses']['done'], $again['apps_moved'], $again['apps_split'], $again['teachers_added'], $again['teachers_existing']), array(4, 0, 0, 0, 3),
    'a second run: 4 courses done, nothing new, the 3 teacher rows already there');
  t_eq($count(), $mid, 'and writes nothing');

  // --- Undo
  $u = dh_dregc_undo($batch, TRUE, $uid);
  t_eq(array($u['teachers_deleted'], $u['splits_undone'], $u['moves_undone'], $u['kept']), array(3, 3, 3, 0), 'undo: 3 teacher rows, 3 splits, 3 moves');
  t_eq($count(), $before, 'every table is back to its count before the apply');
  t_eq(array($centre($cid(1)), $count_in($cid(1)), $centre($cid(7)), $count_in($cid(7))), array($S, 4, $S, 2), 'W1 and W7 are whole again, at Thali');
  t_eq(array($n('select a_center from dh_applicant where a_id = :a', array(':a' => $p4)), $n('select ar_center from dh_applicant_reviews where ar_applicant = :a', array(':a' => $p4))), array($S, $S),
    'the Nilaya person and their review are back at Thali');
});

t_done();
