<?php
// DhammaReg course data for the imported Thali courses: right centre (Nilaya / Aranya), gender split, teachers. Sends nothing.
// Run from the Drupal root:
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-courses.php --courses=FILE --teachers=FILE           dry run (writes nothing)
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-courses.php --courses=FILE --teachers=FILE --apply   apply (prints the batch id)
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-courses.php --undo=dregc-YYYYMMDD-HHMMSS           what the undo would do; add --apply to undo
// Add --enrollments=FILE (DhammaReg's revised enrollment file: no header, CourseId as the 2nd of 26 columns) to place the
// courses the sheet alone cannot place (two centres, same dates) by each person's CourseId.
// Add --confirmed=FILE (columns TeacherId, FirstName, LastName, DipiTeacherId) to add teachers whose name matched no DIPI
// teacher, after the owner checked who each one is.
// Running the apply again is safe: what is done is skipped. Undo this before undoing the import itself.
// Prints counts, DIPI course ids, course keys and DhammaReg CourseId / TeacherId only: never names.
// Exit 1 when the run was refused or stopped, or the undo failed.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-courses.inc';

$o = array('apply' => FALSE);
foreach (array_slice($argv, 1) as $a)
{
  if ($a === '--apply') $o['apply'] = TRUE;
  elseif (preg_match('/^--courses=(.+)$/', $a, $m)) $o['courses'] = $m[1];
  elseif (preg_match('/^--teachers=(.+)$/', $a, $m)) $o['teachers'] = $m[1];
  elseif (preg_match('/^--enrollments=(.+)$/', $a, $m)) $o['enrollments'] = $m[1];
  elseif (preg_match('/^--confirmed=(.+)$/', $a, $m)) $o['confirmed'] = $m[1];
  elseif (preg_match('/^--undo=(dregc-\d{8}-\d{6})$/', $a, $m)) $o['undo'] = $m[1];
  else { echo "Unknown option: $a (a mistyped option could do the wrong thing, so nothing was done)\n"; exit(1); }
}
if (!empty($o['undo']) && (isset($o['courses']) || isset($o['teachers']) || isset($o['enrollments']) || isset($o['confirmed']))) { echo "--undo takes only --apply. Nothing was done.\n"; exit(1); }
if (empty($o['undo']) && (empty($o['courses']) || empty($o['teachers']))) { echo "Give --courses=FILE and --teachers=FILE (or --undo=BATCH). Nothing was done.\n"; exit(1); }
foreach (array_unique(dh_dregc_site_centres()) as $c)
  if (!db_query('select 1 from dh_center where c_id = :c', array(':c' => $c))->fetchField()) { echo "Centre $c does not exist here. Nothing was done.\n"; exit(1); }
// The import's lock: never beside a back-fill, the import or another run of this tool.
if (!lock_acquire('dh_student_backfill', 3600)) { echo "A back-fill, the import or another run is going on. Nothing was done.\n"; exit(1); }
$uid = dh_system_uid();
$stop = function ($what, $e) {
  $sqlstate = ($e instanceof PDOException && isset($e->errorInfo[0])) ? $e->errorInfo[0] : $e->getCode();
  try { watchdog('DhammaRegImport', 'Course data @w: @m', array('@w' => $what, '@m' => (string) $e), WATCHDOG_ERROR); } catch (Throwable $w) { }
  echo 'STOP: ' . get_class($e) . ' ' . $sqlstate . " (full message in the DhammaRegImport log); each course is all-or-nothing, what is done stays; fix the cause and run again\n";
  try { lock_release('dh_student_backfill'); } catch (Throwable $w) { }
  exit(1);
};

if (!empty($o['undo']))
{
  if (!db_query('select 1 from dh_import_log where il_source = :s and il_batch = :b limit 1', array(':s' => DH_DREG_SOURCE, ':b' => $o['undo']))->fetchField())
  {
    echo "No log rows for batch {$o['undo']}: nothing was done\n";
    lock_release('dh_student_backfill');
    exit(1);
  }
  try { $r = dh_dregc_undo($o['undo'], $o['apply'], $uid); } catch (Throwable $e) { $stop('undo ' . $o['undo'], $e); }
  echo ($o['apply'] ? 'UNDO of ' : 'UNDO WOULD reverse ') . $o['undo'] . ': log rows ' . json_encode($r['log_rows']) . "\n";
  if ($o['apply'])
    echo "  teacher rows deleted {$r['teachers_deleted']}, kept {$r['teachers_kept']} (changed by staff since); splits undone {$r['splits_undone']}; "
      . "courses moved back {$r['moves_undone']}; kept {$r['kept']} (staff moved or changed them since)\n";
  lock_release('dh_student_backfill');
  exit(0);
}

try
{
  $c = dh_dregc_read_courses($o['courses']);
  $t = dh_dregc_read_teachers($o['teachers']);
  $ids = isset($o['enrollments']) ? dh_dregc_read_enrollment_ids($o['enrollments']) : NULL;
  $conf = isset($o['confirmed']) ? dh_dregc_read_confirmed($o['confirmed']) : NULL;
}
catch (Throwable $e)
{
  echo 'Cannot read the files: ' . $e->getMessage() . ". Nothing was done.\n";
  lock_release('dh_student_backfill');
  exit(1);
}
echo 'course sheet: ' . count($c['courses']) . " courses ({$c['skipped']} rows skipped); teachers: " . count($t['rows']) . " rows ({$t['skipped']} skipped)\n";
if ($ids)
  echo "enrollment file (CourseId): {$ids['rows']} rows, " . (count($ids['ids']) - $ids['ambiguous']) . " people with a CourseId, {$ids['ambiguous']} with two CourseIds, "
    . "{$ids['no_cid']} rows without a CourseId, {$ids['bad_date']} with a bad date\n";
if ($conf !== NULL)
  echo 'teachers checked by the owner: ' . count($conf) . " in the file\n";
$batch = 'dregc-' . date('Ymd-His');
echo ($o['apply'] ? "APPLY, batch id $batch" : 'DRY RUN (nothing is written)') . ", letters OFF\n";
try
{
  $s = dh_dregc_run($c['courses'], $t['rows'], array('apply' => $o['apply'], 'batch' => $batch, 'uid' => $uid) + ($ids ? array('cids' => $ids['ids']) : array())
    + ($conf ? array('confirmed' => $conf) : array()));
}
catch (Throwable $e)
{
  $stop('run ' . $batch, $e);
}
if ($s['refused'])
{
  echo "REFUSED: {$s['refused']}. Nothing was done.\n";
  lock_release('dh_student_backfill');
  exit(1);
}
echo 'courses: ' . json_encode($s['courses']) . "\n";
echo "applications " . ($o['apply'] ? '' : 'to be ') . "moved with their course: {$s['apps_moved']} (courses per new centre " . json_encode($s['to_centre']) . "); "
  . "moved to a split course: {$s['apps_split']}\n";
echo "teacher rows " . ($o['apply'] ? 'added' : 'to add') . ": {$s['teachers_added']} (matched by " . json_encode($s['teacher_how']) . "); already there: {$s['teachers_existing']}\n";
echo 'teacher rows not added: ' . json_encode($s['teacher_skipped']) . "\n";
if ($s['confirmed_unused'])
  echo "  lines of the owner's file that match no teacher of a placed course (DhammaReg code): " . implode(', ', $s['confirmed_unused']) . "\n";
foreach (array('code_only', 'conflict', 'several', 'not_found', 'role') as $k)
  if (!empty($s['teacher_lists'][$k]))
    echo "  $k (CourseId TeacherId): " . implode(', ', $s['teacher_lists'][$k]) . "\n";
if ($s['courseid_list']) echo "courses placed by CourseId ({$s['split_by_courseid']} split; DIPI id, key, what, centres):\n  " . implode("\n  ", $s['courseid_list']) . "\n";
if ($s['wait_list']) echo "courses that wait for DhammaReg's CourseId (DIPI id, key):\n  " . implode("\n  ", $s['wait_list']) . "\n";
if ($s['no_sheet_list']) echo "imported courses not in the sheet (DIPI id, key):\n  " . implode("\n  ", $s['no_sheet_list']) . "\n";
lock_release('dh_student_backfill');
exit(0);
