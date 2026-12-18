<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
echo "DhammaReg import tool (command line)\n";
// Runs the tool as a child process from the Drupal root (this test is run from there too). Returns array(exit code, output).
$TOOL = 'sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-import.php';
function t_tool($args) {
  global $TOOL;
  exec(escapeshellarg(PHP_BINARY) . ' ' . escapeshellarg($TOOL) . ' ' . $args . ' 2>&1', $out, $code);
  return array($code, implode("\n", $out));
}
$n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };
$tables = array('dh_course', 'dh_course_log', 'dh_course_stat', 'dh_applicant', 'dh_applicant_attended', 'dh_applicant_extra', 'dh_applicant_course',
  'dh_applicant_reviews', 'dh_import_log', 'dh_student', 'dh_student_course', 'dh_student_course_input');
$counts = function () use ($tables, $n) { $o = array(); foreach ($tables as $t) $o[$t] = $n("select count(*) from $t"); return $o; };
$dir = dreg_tmpdir();
$tag = mt_rand(100000, 999999);
$S = dreg_write_csv("$dir/s.csv", dreg_student_head(), array(dreg_student("ZZQ{$tag}1", array('Comments' => 'Zzq note')), dreg_student("ZZQ{$tag}2")));
$E = dreg_write_csv("$dir/e.csv", dreg_enroll_head(), array(dreg_enroll("ZZQ{$tag}1", '10day', '2016-03-02', '2016-03-13'),
  dreg_enroll("ZZQ{$tag}2", '10day', '2016-03-02', '2016-03-13', 'Left early')));
$E2 = dreg_write_csv("$dir/e2.csv", dreg_enroll_head(), array(dreg_enroll("ZZQ{$tag}1", 'Zzqnew', '2016-04-02', '2016-04-03')));
$files = '--students=' . escapeshellarg($S) . ' --enrollments=' . escapeshellarg($E);

$before = $counts();
foreach (array('--bogus' => 'unknown option', '--apply' => 'no files', '--students=x' => 'one file', '--undo=dreg-1' => 'bad batch id',
  "--undo=dreg-20991231-000000 $files" => 'undo with files', "$files --resume=dreg-20991231-000000" => 'resume without apply',
  "$files --centre=0" => 'centre 0', "$files --limit=0" => 'limit 0', "$files --centre=999999999" => 'a centre that does not exist') as $args => $what) {
  list($code, $out) = t_tool($args);
  t_eq($code, 1, "exit code 1: $what");
  t_ok(strpos($out, 'DRY RUN') === FALSE && strpos($out, 'APPLY') === FALSE && strpos($out, 'UNDO') === FALSE, "nothing started: $what");
}
t_eq($counts(), $before, 'the bad options wrote nothing');

// A well-formed batch id that was never imported: refused with one line, before any write.
foreach (array("$files --apply --resume=dreg-20991231-000000" => 'resume', '--undo=dreg-20991231-000000 --apply' => 'undo') as $args => $what) {
  list($code, $out) = t_tool($args);
  t_eq($code, 1, "exit code 1: $what of an unknown batch");
  t_eq($out, 'No import log rows for batch dreg-20991231-000000: nothing was done', "the one-line message: $what of an unknown batch");
}
t_eq($counts(), $before, 'the unknown batches wrote nothing');
t_ok(lock_acquire('dh_student_backfill', 5), 'the lock was released'); lock_release('dh_student_backfill');

$cen = t_make_centre();                                  // committed: the tool runs in another process; removed at the end
$batch = '';
try {
  list($code, $out) = t_tool("$files --centre=$cen");
  t_eq($code, 0, 'dry run: exit 0');
  t_ok(strpos($out, 'DRY RUN (nothing is written)') !== FALSE && strpos($out, 'TOTAL: ') !== FALSE, 'dry run output');
  t_ok(strpos($out, '"applications_new":2') !== FALSE && strpos($out, '"courses_new":1') !== FALSE, 'dry run counts');
  t_ok(strpos($out, 'Zzq') === FALSE && strpos($out, 'example.invalid') === FALSE, 'no names or emails on the screen');
  t_eq($counts(), $before, 'the dry run wrote nothing');

  list($code, $out) = t_tool('--students=' . escapeshellarg($S) . ' --enrollments=' . escapeshellarg($E2) . " --centre=$cen");
  t_eq($code, 1, 'a refused course: exit 1');
  t_ok(strpos($out, 'Course types not in the map: Zzqnew') !== FALSE && strpos($out, 'Refused courses') !== FALSE, 'the refused course is listed');

  list($code, $out) = t_tool("$files --centre=$cen --apply");
  t_eq($code, 0, 'apply: exit 0');
  t_ok(preg_match('/APPLY, batch id (dreg-\d{8}-\d{6})/', $out, $m) === 1, 'the batch id is printed');
  $batch = $m[1];
  t_ok(strpos($out, 'Zzq') === FALSE && strpos($out, 'example.invalid') === FALSE, 'no names or emails on the screen');
  $mid = $counts();
  t_eq(array($mid['dh_course'] - $before['dh_course'], $mid['dh_applicant'] - $before['dh_applicant'], $mid['dh_applicant_reviews'] - $before['dh_applicant_reviews']), array(1, 2, 1), '1 course, 2 applications, 1 review');
  t_eq($n("select count(*) from dh_import_log il join dh_applicant a on a.a_id = il.il_row where il.il_batch = :b and il.il_table = 'dh_applicant' and a.a_attended_mail is null",
    array(':b' => $batch)), 0, 'every application dated as mailed');

  list($code, $out) = t_tool("$files --centre=$cen --apply --resume=$batch");
  t_eq($code, 0, 'resume: exit 0');
  t_ok(strpos($out, '"applications_new":0') !== FALSE && strpos($out, '"applications_done":2') !== FALSE, 'a resumed run skips what is done');
  t_eq($counts(), $mid, 'and writes nothing');

  list($code, $out) = t_tool("--undo=$batch");
  t_eq($code, 0, 'undo dry run: exit 0');
  t_ok(strpos($out, "UNDO WOULD reverse $batch") !== FALSE, 'undo dry run output');
  t_eq($counts(), $mid, 'the undo dry run wrote nothing');

  list($code, $out) = t_tool("--undo=$batch --apply");
  t_eq($code, 0, 'undo: exit 0');
  t_ok(strpos($out, 'applications deleted 2, kept 0') !== FALSE && strpos($out, 'courses deleted 1, kept 0') !== FALSE, 'undo counts');
  $batch = '';
  t_eq($counts(), $before, 'every table is back as before');
}
finally {
  if ($batch !== '') t_tool("--undo=$batch --apply");    // a failed step must not leave rows behind
  db_delete('dh_center')->condition('c_id', $cen)->execute();
}
t_done();
