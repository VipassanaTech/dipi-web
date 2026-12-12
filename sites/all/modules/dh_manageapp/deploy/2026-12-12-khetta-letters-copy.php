<?php
// One-time (owner, 12 Dec 2026): Dhamma Khetta 2 (centre 370) gets all letters and letter fields of Dhamma Khetta
// (centre 32); its own starter letters are deleted, so its letters are a copy of Khetta's. inc/letters-copy.inc.
// As System, in one transaction; the Letter Change Log records every delete, copy and field change.
// Dry run by default (counts, ids and field names only). Run from the Drupal root:
//   dry run:  php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-khetta-letters-copy.php
//   apply:    php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-khetta-letters-copy.php --apply --backup=/root/backups/<dir>/khetta2-letters-before.json
//   undo:     php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-khetta-letters-copy.php --undo --backup=/root/backups/<dir>/khetta2-letters-before.json
// --apply first writes the backup (centre 370's letters and fields, whole rows; never over an existing file), then
// copies, then adds what it did to the backup. --undo puts centre 370's own letters (same ids) and fields back,
// unless a copy was changed since.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
require_once dirname(__DIR__) . '/inc/letters-copy.inc';   // one-time code: the site itself does not load it

$FROM = 32;    // Dhamma Khetta
$TO = 370;     // Dhamma Khetta 2
$mode = 'dry'; $backup = '';
foreach (array_slice($argv, 1) as $arg)
{
	if ($arg === '--apply' || $arg === '--undo')
		$mode = substr($arg, 2);
	elseif (strpos($arg, '--backup=') === 0)
		$backup = substr($arg, 9);
	else
	{
		echo "Unknown option: $arg (nothing was done)\n";
		exit(1);
	}
}
if ($mode != 'dry' && $backup === '')
{
	echo "--$mode needs --backup=<file>. Nothing was done.\n";
	exit(1);
}
$SYSTEM = dh_system_uid();
db_query("SET SESSION innodb_lock_wait_timeout = 5");   // a short wait gives up instead of holding up the site

if ($mode == 'undo')
{
	$data = is_readable($backup) ? json_decode(file_get_contents($backup), TRUE) : NULL;
	if (!is_array($data) || (int) $data['from'] !== $FROM || (int) $data['to'] !== $TO)
	{
		echo "Cannot read the backup $backup (or it is not for centres $FROM -> $TO). Nothing was done.\n";
		exit(1);
	}
	$u = dh_letters_copy_undo($data, $SYSTEM);
	echo $u['msg'], "\n";
	exit($u['ok'] ? 0 : 1);
}

try
{
	$p = dh_letters_copy_plan($FROM, $TO);
}
catch (Exception $e)
{
	echo $e->getMessage(), " Nothing was done.\n";
	exit(1);
}
$name = function ($c) { return db_query("select c_name from dh_center where c_id = :c", array(':c' => $c))->fetchField(); };
$fname = function ($ids) { return $ids ? implode(', ', db_query("select lf_name from dh_letter_fields where lf_id in (:ids) order by lf_name", array(':ids' => $ids))->fetchCol()) : '-'; };
echo "From centre $FROM (" . $name($FROM) . ") to centre $TO (" . $name($TO) . ")\n";
if ($p['same'])
{
	echo "Centre $TO already has the same letters and fields as centre $FROM. Nothing to do.\n";
	exit(0);
}
echo "Letters of $TO to delete: " . count($p['delete']) . "\n";
echo "Letters of $FROM to copy: " . count($p['copy']) . " ($p[copy_active] active, $p[copy_inactive] inactive, $p[attachments] with an attachment)\n";
echo "Fields of $TO: change " . count($p['field_update']) . " (" . $fname($p['field_update']) . "), remove " . count($p['field_remove']) . " (" . $fname($p['field_remove'])
	. "), add " . count($p['field_add']) . " (" . $fname($p['field_add']) . "), already the same $p[field_same]\n";
if ($p['delete'])
	echo "SMS records that point to a letter being deleted: " . db_query("select count(*) from dh_center_sms where cs_center = :c and cs_letter in (:ids)",
		array(':c' => $TO, ':ids' => $p['delete']))->fetchField() . "\n";
$snap = dh_letters_copy_snapshot($FROM, $TO);
try
{
	$json = dh_letters_copy_encode($snap);
}
catch (Exception $e)
{
	echo $e->getMessage(), " Nothing was done.\n";
	exit(1);
}
echo "Backup size: " . strlen($json) . " bytes\n";
if ($mode == 'dry')
{
	echo "Dry run: nothing was changed.\n";
	exit(0);
}

if (file_exists($backup))
{
	echo "The backup file $backup already exists. Nothing was done.\n";
	exit(1);
}
if (@file_put_contents($backup, $json) === FALSE)
{
	echo "Could not write the backup file $backup. Nothing was done.\n";
	exit(1);
}
@chmod($backup, 0600);
try
{
	$res = dh_letters_copy_apply($snap, $SYSTEM);
}
catch (Exception $e)
{
	echo 'Failed: ' . $e->getMessage() . "\n";
	exit(1);
}
$snap['result'] = $res;
if (@file_put_contents($backup, dh_letters_copy_encode($snap)) === FALSE)
	echo "Could not add the result to the backup file. Keep this for the undo: " . json_encode($res) . "\n";
echo "Done as System at $res[at]: deleted $res[letters_deleted] letters, copied " . count($res['letters_added']) . " letters (ids "
	. min($res['letters_added']) . '-' . max($res['letters_added']) . "); fields: " . count($p['field_update']) . " changed, " . count($p['field_remove']) . " removed, "
	. count($res['fields_added']) . " added. Backup: $backup\n";
