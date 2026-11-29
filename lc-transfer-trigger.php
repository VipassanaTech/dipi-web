<?php
// The email review link (applicant site review-lc.php) passes an LC review to another teacher through this script:
//   php lc-transfer-trigger.php <application-id> reco|area <new teacher, base64> [comment, base64]
// Run from the DIPI root. Prints one JSON line {"ok":true|false,"msg":"..."}; exit code 0 when done, 1 when nothing was changed.
// The work is in sites/all/modules/dh_manageapp/inc/lc-transfer.inc - the same steps as the AT Portal transfer.
if (php_sapi_name() !== 'cli') { echo "Command line only.\n"; exit(1); }
define('DRUPAL_ROOT', getcwd());
$_SERVER['REMOTE_ADDR'] = '127.0.0.1'; $_SERVER['HTTP_HOST'] = 'localhost'; $_SERVER['SCRIPT_NAME'] = '/index.php';
require_once DRUPAL_ROOT . '/includes/bootstrap.inc';
drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
$r = dh_lc_transfer_cli($argv);
echo $r['out'] . "\n";
exit($r['code']);
