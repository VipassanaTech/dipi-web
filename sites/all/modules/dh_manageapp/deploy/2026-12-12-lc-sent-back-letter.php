<?php
// One-time: the student's letter "Area AT Sent Back" (owner, 12 Dec 2026): the Area AT sent the long-course application
// back to the Recommending AT. Only the two teacher names, never the Area AT's reason. Added as an automatic LC letter
// (status LC Automatic, all course types) to the template centre 0, then copied to every centre that does not have it
// (inc/lc-letters-complete.inc, as on 27 Nov), as System, so the Letter Change Log records each one.
// Dry run by default (counts and centre ids only). Run from the Drupal root:
//   dry run:  php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-lc-sent-back-letter.php
//   apply:    php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-lc-sent-back-letter.php --apply --backup=/root/backups/<dir>/sent-back-letters-added.json
//   undo:     php7.3 sites/all/modules/dh_manageapp/deploy/2026-12-12-lc-sent-back-letter.php --undo --backup=/root/backups/<dir>/sent-back-letters-added.json
// --apply writes the new letter ids to the backup file (never over an existing file). --undo deletes those letters unless a
// centre changed one since. A second --apply adds nothing.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
require_once dirname(__DIR__) . '/inc/lc-letters-complete.inc';   // one-time code: the site itself does not load it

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
$SYSTEM = 15;
$NAME = 'Area AT Sent Back';
$letter = array(
	'subject' => 'Your long course application for [CourseType] from [StartDate] to [EndDate]',
	'body' => '<p>Dear [FirstName]&nbsp;[LastName],</p><p>Your long course application for [CourseName] has been sent back by the Area Teacher [PreviousAreaTeacher] to your Recommending Assistant Teacher [RecommendingAT] for another review. Your application is now again with your Recommending Assistant Teacher. You may contact them to discuss it.</p><p>Regards,</p><p>[Footer]</p>',
	'sms' => 'Your long course application for [CourseName] has been sent back by the Area Teacher [PreviousAreaTeacher] to your Recommending Assistant Teacher [RecommendingAT] for another review. You may contact them to discuss it.',
);

if ($mode == 'undo')
{
	$ids = is_readable($backup) ? json_decode(file_get_contents($backup), TRUE) : NULL;
	if (!is_array($ids))
	{
		echo "Cannot read the backup $backup. Nothing was done.\n";
		exit(1);
	}
	list($n, $kept) = dh_lc_complete_rollback($ids);
	echo "Undo: $n of " . count($ids) . " added letters deleted; $kept kept because a centre changed them since.\n";
	exit(0);
}

// the template first (a centre's copy is made from it), then every centre that has no letter of that name
$in_template = (bool) db_query("select 1 from dh_letter where l_center = 0 and l_name = :n limit 1", array(':n' => $NAME))->fetchField();
$centres = db_query("select distinct l.l_center from dh_letter l join dh_center c on c.c_id = l.l_center where l.l_center > 0
	and not exists (select 1 from dh_letter m where m.l_center = l.l_center and m.l_name = :n) order by l.l_center", array(':n' => $NAME))->fetchCol();
echo "Template centre 0: " . ($in_template ? 'already has it' : 'will get it') . "\n";
echo "Centres to get it: " . count($centres) . ($centres ? ' (' . implode(',', $centres) . ')' : '') . "\n";
if ($mode == 'dry')
{
	echo "Dry run: nothing was changed.\n";
	exit(0);
}
if ($in_template && !$centres)
{
	echo "Nothing to add.\n";
	exit(0);
}
if (file_exists($backup))
{
	echo "The backup file $backup already exists. Nothing was done.\n";
	exit(1);
}
$now = date('Y-m-d H:i:s');
$ids = array();
$txn = db_transaction();
try
{
	if (!$in_template)
		$ids[] = (int) db_insert('dh_letter')->fields(array('l_center' => 0, 'l_event' => DH_LETTER_LC_AUTO_STATUS, 'l_course_type' => 0, 'l_name' => $NAME,
			'l_subject' => $letter['subject'], 'l_body' => $letter['body'], 'l_sms' => $letter['sms'], 'l_attachment' => '', 'l_deleted' => 0,
			'l_created' => $now, 'l_created_by' => $SYSTEM, 'l_updated' => $now, 'l_updated_by' => $SYSTEM))->execute();
	$plan = array_values(array_filter(dh_lc_complete_plan(), function ($p) { return $p['key'] == 'a_sent_back'; }));
	$ids = array_merge($ids, dh_lc_complete_apply($plan, $SYSTEM));
}
catch (Exception $e)
{
	$txn->rollback();
	echo 'Failed: ' . $e->getMessage() . " Nothing was changed.\n";
	exit(1);
}
unset($txn);
if (@file_put_contents($backup, json_encode($ids)) === FALSE)
	echo "Could not write the backup file. The new letter ids: " . json_encode($ids) . "\n";
echo "Added " . count($ids) . " letters as System (template " . ($in_template ? 'had it' : '1') . ", centres " . (count($ids) - ($in_template ? 0 : 1)) . "). Backup: $backup\n";
