<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-courses.inc';
echo "DhammaReg course data tool (command line)\n";
// Runs the tool as a child process from the Drupal root (this test is run from there too). Returns array(exit code, output).
$TOOL = 'sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-courses.php';
function t_tool($args) {
  global $TOOL;
  exec(escapeshellarg(PHP_BINARY) . ' ' . escapeshellarg($TOOL) . ' ' . $args . ' 2>&1', $out, $code);
  return array($code, implode("\n", $out));
}
$n = function ($sql, $a = array()) { return (int) db_query($sql, $a)->fetchField(); };
$tables = array('dh_course', 'dh_course_log', 'dh_course_stat', 'dh_applicant', 'dh_applicant_reviews', 'dh_student_course', 'dh_course_teacher', 'dh_import_log', 'dh_log');
$counts = function () use ($tables, $n) { $o = array(); foreach ($tables as $t) $o[$t] = $n("select count(*) from $t"); return $o; };
$dir = dreg_tmpdir();
$row = function ($site) { return array_merge(array('ZZQ1', 'ZZQ', '10day', '2011-01-02', '2011-01-13', $site, 0, 0), array_fill(0, 10, 0)); };
$C = dreg_write_csv("$dir/c.csv", dh_dregc_course_columns(), array($row('Dhamma Thali')));
$CU = dreg_write_csv("$dir/cu.csv", dh_dregc_course_columns(), array($row('Zzq Nowhere')));
$T = dreg_write_csv("$dir/t.csv", dh_dregc_teacher_columns(), array(array('ZZQ', 'ZZQ1', 'Conducting', '**', '', '')));
$files = '--courses=' . escapeshellarg($C) . ' --teachers=' . escapeshellarg($T);

$before = $counts();
foreach (array('--bogus' => 'unknown option', '--apply' => 'no files', '--courses=x' => 'one file', '--undo=dregc-1' => 'bad batch id',
  "--undo=dregc-20991231-000000 $files" => 'undo with files', '--courses=' . escapeshellarg("$dir/none.csv") . ' --teachers=' . escapeshellarg($T) => 'a file that is not there') as $args => $what) {
  list($code, $out) = t_tool($args);
  t_eq($code, 1, "exit code 1: $what");
  t_ok(strpos($out, 'DRY RUN') === FALSE && strpos($out, 'APPLY') === FALSE && strpos($out, 'UNDO') === FALSE, "nothing started: $what");
}
list($code, $out) = t_tool('--undo=dregc-20991231-000000 --apply');
$line = 'No log rows for batch dregc-20991231-000000: nothing was done';            // (a local php7.3 may print a Composer notice first)
t_ok($code == 1 && substr($out, -strlen($line)) === $line, 'an undo of a batch that never ran: one line, nothing done');
t_eq($counts(), $before, 'the bad options wrote nothing');

// A site name not in the list refuses the run, even with --apply.
list($code, $out) = t_tool('--courses=' . escapeshellarg($CU) . ' --teachers=' . escapeshellarg($T) . ' --apply');
t_eq($code, 1, 'an unknown site name: exit code 1');
t_ok(strpos($out, 'REFUSED') !== FALSE && strpos($out, 'Zzq Nowhere') !== FALSE, 'and the output names the site');
t_eq($counts(), $before, 'the refused run wrote nothing');

// A dry run writes nothing and prints counts.
list($code, $out) = t_tool($files);
t_eq($code, 0, 'dry run: exit code 0');
t_ok(strpos($out, 'DRY RUN (nothing is written)') !== FALSE && strpos($out, 'courses: {') !== FALSE, 'dry run: says so and prints the course counts');
t_ok(strpos($out, 'teacher rows not added: {"not_imported":1}') !== FALSE, 'dry run: a teacher of a course that was never imported is counted as not_imported');
t_eq($counts(), $before, 'the dry run wrote nothing');

// --enrollments: the revised enrollment file (no header, CourseId as the 2nd of 26 columns) places courses that wait.
$GLOBALS['dreg_location'] = 'ZZQ';
$e = dreg_enroll('ZZQT1', '10day', '2011-01-02', '2011-01-13');
$plain = function ($path, $rows) { $s = ''; foreach ($rows as $r) $s .= '"' . implode('","', $r) . "\"\r\n"; file_put_contents($path, $s); return $path; };
$E = $plain("$dir/e.csv", array(array_merge(array($e[0], 'ZZQ1'), array_slice($e, 1))));
$EOLD = $plain("$dir/eold.csv", array($e));
list($code, $out) = t_tool("$files --enrollments=" . escapeshellarg($EOLD));
t_ok($code == 1 && strpos($out, 'Cannot read the files') !== FALSE && strpos($out, 'CourseId') !== FALSE, 'the old enrollment file (25 columns) is refused, saying why');
list($code, $out) = t_tool('--undo=dregc-20991231-000000 --enrollments=' . escapeshellarg($E));
t_ok($code == 1 && strpos($out, 'UNDO') === FALSE, '--undo with --enrollments: refused');
list($code, $out) = t_tool("$files --enrollments=" . escapeshellarg($E));
t_eq($code, 0, 'dry run with the enrollment file: exit code 0');
t_ok(strpos($out, 'enrollment file (CourseId): 1 rows, 1 people with a CourseId, 0 with two CourseIds, 0 rows without a CourseId, 0 with a bad date') !== FALSE,
  'it prints what it read from the enrollment file');
t_eq($counts(), $before, 'and wrote nothing');

// --confirmed: the owner's checked teachers (TeacherId, FirstName, LastName, DipiTeacherId).
$tid = $n('select min(t_id) from dh_teacher');
$gone = 1 + $n('select max(t_id) from dh_teacher');
$CF = dreg_write_csv("$dir/cf.csv", array('TeacherId', 'FirstName', 'LastName', 'DipiTeacherId'), array(array('ZZQX9', 'Zzq', 'Nobody', $tid)));
$CFBAD = dreg_write_csv("$dir/cfbad.csv", array('TeacherId', 'FirstName', 'LastName', 'DipiTeacherId'), array(array('ZZQX9', 'Zzq', 'Nobody', $gone)));
list($code, $out) = t_tool('--undo=dregc-20991231-000000 --confirmed=' . escapeshellarg($CF));
t_ok($code == 1 && strpos($out, 'UNDO') === FALSE, '--undo with --confirmed: refused');
list($code, $out) = t_tool("$files --confirmed=" . escapeshellarg($CFBAD));
t_ok($code == 1 && strpos($out, 'Cannot read the files') !== FALSE && strpos($out, "teacher $gone") !== FALSE && strpos($out, 'Zzq') === FALSE,
  'a DIPI teacher id that does not exist: refused, naming the id and the code, not the name');
list($code, $out) = t_tool("$files --confirmed=" . escapeshellarg($CF));
t_eq($code, 0, 'dry run with the owner\'s file: exit code 0');
t_ok(strpos($out, 'teachers checked by the owner: 1 in the file') !== FALSE, 'it prints how many teachers the file holds');
t_ok(strpos($out, "lines of the owner's file that match no teacher of a placed course (DhammaReg code): ZZQX9") !== FALSE && strpos($out, 'Nobody') === FALSE,
  'a line that matches no teacher of a placed course is listed by its code only');
t_eq($counts(), $before, 'and wrote nothing');

t_done();
