<?php
// Assign Teachers page (AT Scheduling), 24 Dec 2026:
// - the teacher picked in the Teacher / Trainee Teacher box ("<code>-<gender>") goes to the database as values
//   (dh_assign_teacher_find), so text typed into the box can never change the query;
// - the trainee "Delete" link removes a trainee only with its own token (a link from someone else does nothing), only a
//   plain number, and only a Training row of the course in the address (dh_del_trainee_teacher_do).
// The submit and page functions themselves are not run here: they redirect (exit) and send emails.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-assign-teacher-sql.php
require __DIR__ . '/lib.php';

$active = db_query("select t_id, t_code, t_gender from dh_teacher where t_status = 'Active' and t_code <> '' and t_code not like '%-%' order by t_id limit 1")->fetchAssoc();
$trainee = db_query("select t_id, t_code, t_gender from dh_teacher where t_status = 'Training' and t_code <> '' and t_code not like '%-%' order by t_id limit 1")->fetchAssoc();
t_ok($active && $trainee, 'local data has an Active teacher and a Trainee Teacher to look up');

echo "Teacher box\n";
t_eq(dh_assign_teacher_find($active['t_code'] . '-' . $active['t_gender']), (int) $active['t_id'], 'a normal pick finds the teacher');
t_eq(dh_assign_teacher_find($trainee['t_code'] . '-' . $trainee['t_gender'], TRUE), (int) $trainee['t_id'], 'Trainee box: a normal pick finds the trainee');
t_ok(dh_assign_teacher_find($active['t_code'] . '-' . $active['t_gender'], TRUE) === FALSE, 'Trainee box: an Active teacher is not a trainee');
t_ok(dh_assign_teacher_find('ZZQNOSUCHCODE-M') === FALSE, 'unknown code: nothing found');
t_ok(dh_assign_teacher_find($active['t_code']) === FALSE, 'no gender part: nothing found');
t_ok(dh_assign_teacher_find(array($active['t_code'] . '-' . $active['t_gender'])) === FALSE, 'not text: nothing found');
foreach (array(FALSE, TRUE) as $training) {
	$box = $training ? 'Trainee box' : 'Teacher box';
	t_ok(dh_assign_teacher_find("X' or '1'='1-M", $training) === FALSE, "$box: database text in the code part finds nothing");
	t_ok(dh_assign_teacher_find($active['t_code'] . "-M' or '1'='1", $training) === FALSE, "$box: database text in the gender part finds nothing");
	t_ok(dh_assign_teacher_find("X' union select 99999999 #-M", $training) === FALSE, "$box: a joined query finds nothing");
}

echo "Trainee Delete link\n";
t_in_txn(function () use ($active, $trainee) {
	$a = t_make_course(array('c_name' => 'TEST assign-teacher A'));
	$b = t_make_course(array('c_name' => 'TEST assign-teacher B'));
	$row = db_query("select * from dh_course_teacher order by ct_id desc limit 1")->fetchAssoc();
	unset($row['ct_id']);
	$add = function ($course, $teacher, $type) use ($row) {
		return (int) db_insert('dh_course_teacher')->fields(array_merge($row, array('ct_course' => $course, 'ct_teacher' => $teacher,
			'ct_type' => $type, 'ct_group' => 1, 'ct_status' => 'Confirmed')))->execute();
	};
	$tr_a = $add($a, $trainee['t_id'], 'Training');
	$tr_b = $add($b, $trainee['t_id'], 'Training');
	$cond_a = $add($a, $active['t_id'], 'Conducting');
	$tok = function ($id) { return drupal_get_token('del-trainee-teacher-' . $id); };
	$there = function ($id) { return (bool) db_query("select count(*) from dh_course_teacher where ct_id = :id", array(':id' => $id))->fetchField(); };

	t_ok(dh_del_trainee_teacher_do($a, "$tr_a or 1=1", $tok("$tr_a or 1=1")) === FALSE, 'database text as the number: refused');
	t_ok(dh_del_trainee_teacher_do($a, "1e3", $tok("1e3")) === FALSE, 'not a plain number: refused');
	t_ok(dh_del_trainee_teacher_do($a, $tr_b, $tok($tr_b)) === FALSE && $there($tr_b), "another course's trainee: refused, kept");
	t_ok(dh_del_trainee_teacher_do($a, $cond_a, $tok($cond_a)) === FALSE && $there($cond_a), 'a Conducting teacher: refused, kept');
	t_ok(dh_del_trainee_teacher_do($a, $tr_a, '') === FALSE && $there($tr_a), 'no token (a plain link): refused, kept');
	t_ok(dh_del_trainee_teacher_do($a, $tr_a, $tok($tr_b)) === FALSE && $there($tr_a), "another row's token: refused, kept");
	t_ok(dh_del_trainee_teacher_do($a, $tr_a, array($tok($tr_a))) === FALSE && $there($tr_a), 'token not text: refused, kept');

	$before = (int) db_query("select max(l_id) from dh_log")->fetchField();
	t_ok(dh_del_trainee_teacher_do($a, (string) $tr_a, $tok($tr_a)) === TRUE, 'own course + right token: removed');
	t_ok(!$there($tr_a), 'the trainee row is gone');
	t_ok($there($tr_b) && $there($cond_a), 'the other rows are kept');
	$log = db_query("select l_module, l_identifier, l_event, l_msg from dh_log where l_id > :b and l_module = 'Course-Teacher-Del'", array(':b' => $before))->fetchAssoc();
	t_ok($log && (int) $log['l_identifier'] === $a && $log['l_event'] === 'Delete' && strpos($log['l_msg'], "(assignment $tr_a,") !== FALSE,
		'the removal is in the course Change Log');
	t_ok(dh_del_trainee_teacher_do($a, $tr_a, $tok($tr_a)) === FALSE, 'the same link again: nothing more to remove');
});

$src = file_get_contents(__DIR__ . '/../inc/at-schedule.inc');
t_ok(strpos($src, "t_code='\".\$temp[0]") === FALSE, 'the teacher code is no longer pasted into the query');
t_ok(strpos($src, 'ct_id=$at_app_id') === FALSE, 'the trainee number is no longer pasted into the query');
t_ok(strpos($src, "drupal_get_token('del-trainee-teacher-'") !== FALSE, 'the Delete link carries its token');
t_done();
