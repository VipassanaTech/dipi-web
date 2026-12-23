<?php
// Runs ONE DataTables Editor handler request in its own process and prints its JSON answer. The Editor library sets up
// its database connection with include_once inside each handler, so one process can run one handler call only.
// Command line, local only (lib.php refuses a server). Used by tests; not a test itself.
// Usage: php tool-editor-request.php <drupal path> <uid> <post json file> [mysql @variable to print afterwards]
require __DIR__ . '/lib.php';
$GLOBALS['t_finished'] = TRUE; // not a test: no pass/fail summary
if ($argc < 4) { echo "Usage: tool-editor-request.php <drupal path> <uid> <post json file> [@variable]\n"; exit(0); }

list(, $path, $uid, $post_file) = $argv;
global $user;
$user = user_load((int) $uid);
$_GET['q'] = $path;
$_POST = json_decode(file_get_contents($post_file), TRUE);
$item = menu_get_item($path);
if (!$item || empty($item['page_callback'])) { echo "\n@@JSON@@" . json_encode(array('tool_error' => 'no route')); exit(0); }

// Some handlers end the process themselves, so the answer is printed from a shutdown step.
$var = (!empty($argv[4]) && preg_match('/^\w+$/', $argv[4])) ? $argv[4] : '';
register_shutdown_function(function () use ($var) {
  $out = '';
  while (ob_get_level() > 0) $out = ob_get_clean() . $out;
  echo "\n@@JSON@@" . $out;
  if ($var !== '')
    echo "\n@@VAR@@" . var_export(db_query('select @' . $var)->fetchField(), TRUE);
});
ob_start();
try {
  call_user_func_array($item['page_callback'], $item['page_arguments']);
} catch (Throwable $e) {
  echo json_encode(array('tool_error' => get_class($e) . ': ' . $e->getMessage()));
}
