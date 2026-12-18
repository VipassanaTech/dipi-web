<?php
// One-time import of Dhamma Thali's DhammaReg history (centre 394). NEVER sends email, WhatsApp, SMS or letters.
// Run from the Drupal root:
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-import.php --students=FILE --enrollments=FILE           dry run (writes nothing)
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-import.php --students=FILE --enrollments=FILE --apply   import (prints the batch id)
//   ... --apply --resume=dreg-YYYYMMDD-HHMMSS   carry on a stopped run under the same batch id (what is done is skipped)
//   php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-dhammareg-import.php --undo=dreg-YYYYMMDD-HHMMSS           what the undo would do; add --apply to undo
// --limit=N: only the first N courses. --centre=N: another centre (local tests only; refused on prod).
// Prints counts, course keys and old DhammaReg IDs only: never names, phones, emails or ID numbers.
// Exit 1 when the run stopped, a course was refused, or an undo failed.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-import.inc';
ini_set('memory_limit', '768M');                                  // the two files need about 300 MB

$o = array('apply' => FALSE);
foreach (array_slice($argv, 1) as $a)
{
  if ($a === '--apply') $o['apply'] = TRUE;
  elseif (preg_match('/^--students=(.+)$/', $a, $m)) $o['students'] = $m[1];
  elseif (preg_match('/^--enrollments=(.+)$/', $a, $m)) $o['enrollments'] = $m[1];
  elseif (preg_match('/^--resume=(dreg-\d{8}-\d{6})$/', $a, $m)) $o['resume'] = $m[1];
  elseif (preg_match('/^--undo=(dreg-\d{8}-\d{6})$/', $a, $m)) $o['undo'] = $m[1];
  elseif (preg_match('/^--limit=([1-9]\d*)$/', $a, $m)) $o['limit'] = (int) $m[1];
  elseif (preg_match('/^--centre=([1-9]\d*)$/', $a, $m)) $o['centre'] = (int) $m[1];
  else { echo "Unknown option: $a (a mistyped option could do the wrong thing, so nothing was done)\n"; exit(1); }
}
$prod = stripos((string) db_query('select @@hostname')->fetchField(), 'vri') !== FALSE;
if (isset($o['centre']) && $prod) { echo "--centre is for local tests only; on prod the centre is always " . DH_DREG_CENTRE . ". Nothing was done.\n"; exit(1); }
$centre = isset($o['centre']) ? $o['centre'] : DH_DREG_CENTRE;
if (!empty($o['undo']) && (isset($o['students']) || isset($o['enrollments']) || isset($o['resume']) || isset($o['limit'])))
  { echo "--undo takes only --apply. Nothing was done.\n"; exit(1); }
if (empty($o['undo']) && (empty($o['students']) || empty($o['enrollments'])))
  { echo "Give --students=FILE and --enrollments=FILE (or --undo=BATCH). Nothing was done.\n"; exit(1); }
if (isset($o['resume']) && !$o['apply']) { echo "--resume needs --apply. Nothing was done.\n"; exit(1); }
if (empty($o['undo']) && !db_query('select 1 from dh_center where c_id = :c', array(':c' => $centre))->fetchField())
  { echo "Centre $centre does not exist. Nothing was done.\n"; exit(1); }
// The back-fill's lock: never run beside a back-fill or another import. One hour, extended before every course.
if (!lock_acquire('dh_student_backfill', 3600)) { echo "A back-fill or another import is running. Nothing was done.\n"; exit(1); }
$uid = dh_system_uid();
foreach (array('resume', 'undo') as $k)                    // a batch id with no import log rows is a typo or the wrong database: nothing is done
  if (!empty($o[$k]) && !db_query('select 1 from dh_import_log where il_source = :s and il_batch = :b limit 1', array(':s' => DH_DREG_SOURCE, ':b' => $o[$k]))->fetchField())
  {
    echo "No import log rows for batch {$o[$k]}: nothing was done\n";
    lock_release('dh_student_backfill');
    exit(1);
  }

if (!empty($o['undo']))
{
  try
  {
    $r = dh_dreg_undo($o['undo'], $o['apply'], $uid);
  }
  catch (Throwable $e)
  {
    $sqlstate = ($e instanceof PDOException && isset($e->errorInfo[0])) ? $e->errorInfo[0] : $e->getCode();
    try { watchdog('DhammaRegImport', 'Undo @b: @m', array('@b' => $o['undo'], '@m' => (string) $e), WATCHDOG_ERROR); } catch (Throwable $w) { }
    echo 'STOP: ' . get_class($e) . ' ' . $sqlstate . " (full message in the DhammaRegImport log); what was undone stays undone; fix the cause and run the undo again\n";
    lock_release('dh_student_backfill');
    exit(1);
  }
  $st = array(); foreach ($r['students'] as $k => $v) if ($k[0] !== '_') $st[$k] = $v;
  echo ($o['apply'] ? 'UNDO of ' : 'UNDO WOULD reverse ') . $o['undo'] . "\n";
  echo '  import log rows per table: ' . json_encode($r['log_rows']) . "\n";
  echo '  student change log rows per action: ' . json_encode($st) . "\n";
  $code = 0;
  if ($o['apply'])
  {
    echo "  student rows undone {$r['students']['_undone']}, skipped {$r['students']['_skipped']}, failed {$r['students']['_failed']}\n";
    echo "  applications deleted {$r['applications_deleted']}, kept {$r['applications_kept']} (changed by staff since); "
      . "courses deleted {$r['courses_deleted']}, kept {$r['courses_kept']} (still have applications, teachers or student records)\n";
    if ($r['students']['_failed']) $code = 1;
  }
  else
    echo "  applications that would be kept (changed by staff since): {$r['applications_kept']}\n";
  lock_release('dh_student_backfill');
  exit($code);
}

$t0 = microtime(TRUE);
try
{
  $st = dh_dreg_read_students($o['students']);
  $enr = dh_dreg_read_enrollments($o['enrollments']);
}
catch (Throwable $e)
{
  echo 'Cannot read the files: ' . $e->getMessage() . ". Nothing was done.\n";
  lock_release('dh_student_backfill');
  exit(1);
}
$sel = dh_dreg_select($enr, $st['people']);
unset($enr);
echo "students file: " . count($st['people']) . " people ({$st['rebuilt']} rebuilt from the broken record), {$st['skipped']} rows skipped, {$st['duplicates']} duplicate IDs\n";
echo "enrollments: " . count($sel['rows']) . " rows to import; left out: " . json_encode($sel['left_out']) . "\n";
$batch = isset($o['resume']) ? $o['resume'] : 'dreg-' . date('Ymd-His');
echo ($o['apply'] ? "APPLY, batch id $batch" . (isset($o['resume']) ? ' (resumed)' : '') : 'DRY RUN (nothing is written)') . ", centre $centre, letters OFF\n";
try
{
  $sum = dh_dreg_import($sel, $st['people'], array('centre' => $centre, 'apply' => $o['apply'], 'batch' => $batch, 'uid' => $uid,
    'limit' => isset($o['limit']) ? $o['limit'] : 0,
    'out' => function ($line) { echo $line . "\n"; },
    'tick' => function () { return lock_acquire('dh_student_backfill', 3600); }));
}
catch (Throwable $e)
{
  $sqlstate = ($e instanceof PDOException && isset($e->errorInfo[0])) ? $e->errorInfo[0] : $e->getCode();
  try { watchdog('DhammaRegImport', 'Import @b: @m', array('@b' => $batch, '@m' => (string) $e), WATCHDOG_ERROR); } catch (Throwable $w) { }
  echo 'STOP: ' . get_class($e) . ' ' . $sqlstate . " (full message in the DhammaRegImport log); what is done stays; fix the cause and run again with --resume=$batch\n";
  try { lock_release('dh_student_backfill'); } catch (Throwable $w) { }
  exit(1);
}
$show = $sum;
unset($show['refused'], $show['unknown_types'], $show['stopped']);
echo 'TOTAL: ' . json_encode($show) . ', ' . round(microtime(TRUE) - $t0) . "s\n";
if (!$o['apply'])
  echo "  (people_linked / people_new: a person under two old IDs counts twice here; the apply joins them)\n";
if ($sum['unknown_types']) echo 'Course types not in the map: ' . implode(', ', array_keys($sum['unknown_types'])) . "\n";
if ($sum['refused']) echo "Refused courses (nothing written for them):\n  " . implode("\n  ", $sum['refused']) . "\n";
if ($sum['stopped']) echo "STOP: {$sum['stopped']}\n";
try { lock_release('dh_student_backfill'); } catch (Throwable $w) { }
exit(($sum['stopped'] || $sum['refused']) ? 1 : 0);
