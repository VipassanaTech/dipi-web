<?php
require __DIR__ . '/lib.php';
echo "Application Mode list on the application form\n";
$all = db_query("select td_val1, td_val3 from dh_type_detail where td_key = 'APPLICATION-MODE' and td_val1 <> 'DhammaReg' order by td_val1")->fetchAllKeyed();
$m = dh_application_mode_options('');
t_ok(!isset($m['DhammaReg']), 'a new application cannot pick DhammaReg');
t_eq($m[''], 'Choose', 'Choose is offered');
$rest = $m;
unset($rest['']);
t_eq($rest, $all, 'every other mode is offered with its label');
t_eq(dh_application_mode_options('Manual'), $m, 'an application with another mode sees the same list');
$d = dh_application_mode_options('DhammaReg');
t_eq($d['DhammaReg'], 'DhammaReg (old system)', 'an imported application keeps its mode in the list');
t_eq(count($d), count($m) + 1, 'and nothing else changes');
$src = file_get_contents(dirname(__DIR__) . '/inc/application.inc');
t_ok(strpos($src, "\$modes = dh_application_mode_options(isset(\$edit_data['a_source'])?\$edit_data['a_source']:'');") !== FALSE, 'the form uses the helper');
$search = file_get_contents(dirname(__DIR__) . '/inc/search.inc');
t_ok(strpos($search, "select td_val1, td_val1 from dh_type_detail where td_key='APPLICATION-MODE' order by td_val1") !== FALSE, 'the search filter still offers every mode, DhammaReg included');
t_done();
