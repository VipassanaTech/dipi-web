<?php
// One-time clean-up (owner, 29 Nov 2026; inc/lc-review-links-fix.inc): every teacher review letter carries its link only
// as [ReviewLink]; typed links that end in the letter's own raw code ([RAuth] / [AAuth]) become [ReviewLink], at every
// centre, in the subject, text and SMS (also deleted letters). Run it BEFORE the code that stops filling [RAuth] / [AAuth]:
// the code now running already fills [ReviewLink] for the teacher. Dry run by default (letter ids, centres, statuses,
// address hosts; no letter text). Run from the Drupal root:
//   dry run:  php7.3 sites/all/modules/dh_manageapp/deploy/2026-11-29-lc-review-links.php
//   apply:    php7.3 sites/all/modules/dh_manageapp/deploy/2026-11-29-lc-review-links.php --apply --backup=/root/backups/<dir>/review-links-before.json
//   undo:     php7.3 sites/all/modules/dh_manageapp/deploy/2026-11-29-lc-review-links.php --undo --backup=/root/backups/<dir>/review-links-before.json
// --apply writes the backup (every changed letter's old and new subject, text and SMS) and never over an existing file;
// changes are written as System, so the Letter Change Log shows them. --undo puts back the old texts, except letters
// changed since. A second --apply finds nothing to fix.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/lc-review-links-fix.inc';   // one-time code: the site does not load it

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

if ($mode == 'undo')
{
	$b = is_readable($backup) ? json_decode(file_get_contents($backup), TRUE) : NULL;
	if (!is_array($b) || !isset($b['letters']))
	{
		echo "Cannot read the backup $backup. Nothing was done.\n";
		exit(1);
	}
	$r = dh_lc_links_fix_undo($b['letters'], dh_system_uid());
	echo "Undo: $r[back] letters back; $r[kept] left as they are because they changed since.\n";
	exit(0);
}

$plan = dh_lc_links_fix_plan();
$count = array('fix' => 0, 'left' => 0, 'other' => 0, 'field' => 0);
foreach ($plan as $a)
	$count[$a['do']]++;
echo "Review letters to fix: $count[fix]; to check by hand: $count[left] review letters with a raw code left, $count[other] other letters, $count[field] centre letter fields\n";
foreach ($plan as $a)
{
	if ($a['do'] == 'field')
		echo "  field  lf_id $a[lf_id] centre $a[centre] [$a[name]]\n";
	else
		echo '  ' . str_pad($a['do'], 6) . " l_id $a[l_id] centre $a[centre] $a[event]" . ($a['deleted'] ? ' (deleted)' : '') .
			($a['do'] == 'fix' ? ' parts: ' . implode(',', $a['parts']) . ' hosts: ' . implode(',', $a['hosts']) : '') .
			($a['do'] == 'left' ? ' still has: ' . implode(' ', $a['tokens']) : '') . "\n";
}
if ($mode == 'dry')
{
	echo "Dry run: nothing was changed.\n";
	exit(0);
}
if (!$count['fix'])
{
	echo "Nothing to fix.\n";
	exit(0);
}
if (file_exists($backup))
{
	echo "The backup file $backup already exists. Choose a new file. Nothing was done.\n";
	exit(1);
}
// The backup first, with the letters' texts as they are now; then the change; then the backup again with what was written.
$pre = array();
foreach ($plan as $a)
	if ($a['do'] == 'fix')
		$pre[$a['l_id']] = db_query("select l_subject, l_body, l_sms from dh_letter where l_id = :l", array(':l' => $a['l_id']))->fetchAssoc();
$json = json_encode(array('plan' => $plan, 'before' => $pre, 'made' => date('Y-m-d H:i:s')));
if ($json === FALSE || @file_put_contents($backup, $json) === FALSE || file_get_contents($backup) !== $json)
{
	echo "Cannot write the backup $backup. Nothing was done.\n";
	exit(1);
}
$letters = dh_lc_links_fix_apply($plan, dh_system_uid());
$json = json_encode(array('plan' => $plan, 'before' => $pre, 'letters' => $letters, 'made' => date('Y-m-d H:i:s')));
if ($json === FALSE || @file_put_contents($backup, $json) === FALSE)
	echo "WARNING: could not add the result to the backup. Changed letters (l_id): " . implode(',', array_keys($letters)) . "\n";
echo "Done: " . count($letters) . " letters changed.\n";
$left = 0;
foreach (dh_lc_links_fix_plan() as $a)
	if ($a['do'] == 'fix')
		$left++;
echo "Review letters still to fix: $left\n";
echo "Backup: $backup\nUndo: php7.3 sites/all/modules/dh_manageapp/deploy/" . basename(__FILE__) . " --undo --backup=$backup\n";
