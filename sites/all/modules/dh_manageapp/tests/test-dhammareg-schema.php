<?php
require __DIR__ . '/lib.php';
echo "DhammaReg import: schema\n";
$col = function ($t, $c) {
  return db_query('select COLUMN_TYPE t, IS_NULLABLE n, COLUMN_DEFAULT d from information_schema.COLUMNS where TABLE_SCHEMA = database() and TABLE_NAME = :t and COLUMN_NAME = :c',
    array(':t' => $t, ':c' => $c))->fetchAssoc();
};
foreach (array(array('dh_course', 'from_migration'), array('dh_student', 'from_migration_script')) as $x) {
  $r = $col($x[0], $x[1]);
  t_eq($r['t'], "enum('Yes','No','DhammaReg')", "$x[0].$x[1] takes DhammaReg");
  t_eq($r['n'], 'YES', "$x[0].$x[1] still allows NULL");
  t_eq($r['d'], "'No'", "$x[0].$x[1] still defaults to No");
}
$sc = $col('dh_student_course', 'from_migration_script');
t_eq($sc['t'], "enum('Yes','No')", 'dh_student_course is not changed');
$cols = db_query("select COLUMN_NAME from information_schema.COLUMNS where TABLE_SCHEMA = database() and TABLE_NAME = 'dh_import_log' order by ORDINAL_POSITION")->fetchCol();
t_eq($cols, array('il_id', 'il_source', 'il_batch', 'il_table', 'il_row', 'il_key', 'il_created'), 'dh_import_log has its 7 columns');
$idx = db_query("select distinct INDEX_NAME from information_schema.STATISTICS where TABLE_SCHEMA = database() and TABLE_NAME = 'dh_import_log' order by INDEX_NAME")->fetchCol();
sort($idx);   // binary sort: the column collation orders names without case
t_eq($idx, array('PRIMARY', 'il_batch', 'il_source_key', 'il_table_row'), 'dh_import_log has its keys');
t_eq(db_query("select TABLE_COLLATION from information_schema.TABLES where TABLE_SCHEMA = database() and TABLE_NAME = 'dh_import_log'")->fetchField(), 'utf8mb4_general_ci', 'dh_import_log collation');
$m = db_query("select td_type, td_val2, td_val3, td_val4, td_active from dh_type_detail where td_key = 'APPLICATION-MODE' and td_val1 = 'DhammaReg'")->fetchAll(PDO::FETCH_ASSOC);
t_eq(count($m), 1, 'one DhammaReg application mode');
t_eq($m[0], array('td_type' => 'Application Form', 'td_val2' => '0', 'td_val3' => 'DhammaReg (old system)', 'td_val4' => '', 'td_active' => '1'), 'its values');
t_in_txn(function () {
  $row = array('il_source' => 'DhammaReg', 'il_batch' => 'dreg-20991231-000000', 'il_table' => 'dh_course', 'il_row' => 1, 'il_key' => 'ZZQ|key', 'il_created' => date('Y-m-d H:i:s'));
  db_insert('dh_import_log')->fields($row)->execute();
  $dup = FALSE;
  try { db_insert('dh_import_log')->fields(array('il_batch' => 'dreg-20991231-000001', 'il_row' => 2) + $row)->execute(); }
  catch (PDOException $e) { $dup = TRUE; }
  t_ok($dup, 'the same source + table + key cannot be logged twice');
});
t_done();
