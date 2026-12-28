<?php
// Transfer / Add popup course list (get-courses/<centre number>): the centre number reaches the database only as a
// number; anything else gives an empty list. Since 28 Dec 2026 the list is dh_xfer_target_courses() (the same rule
// for every centre, see test-transfer-add-rules.php), and only for centres the login may Transfer or Add to.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-get-courses.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
	$centre = (int) db_query("select c_center from dh_course where c_center > 0 and c_deleted = 0 order by c_id desc limit 1")->fetchField();
	$up = t_make_course(array('c_center' => $centre, 'c_combined_seat_course' => 0, 'c_start' => date('Y-m-d', strtotime('+20 days')), 'c_end' => date('Y-m-d', strtotime('+30 days')), 'c_name' => 'ZZQ Upcoming'));
	$old = t_make_course(array('c_center' => $centre, 'c_combined_seat_course' => 0, 'c_start' => date('Y-m-d', strtotime('-3 month')), 'c_end' => date('Y-m-d', strtotime('-3 month +10 days')), 'c_name' => 'ZZQ Old'));
	$got = dh_xfer_target_courses((string) $centre);
	$ids = array_map('strval', array_column($got, 'id'));
	t_ok(in_array((string) $up, $ids), 'an upcoming course is listed');
	t_ok(!in_array((string) $old, $ids), 'a course started more than 2 months ago is not listed');
	$ok = TRUE;
	try {
		t_eq(dh_xfer_target_courses("$centre or 1=1"), array(), 'database text after the number: empty list');
		t_eq(dh_xfer_target_courses("0 union select name, pass from users"), array(), 'database text (union): empty list');
		t_eq(dh_xfer_target_courses(''), array(), 'nothing: empty list');
		t_eq(dh_xfer_target_courses(array($centre)), array(), 'not text: empty list');
		t_ok(!dh_xfer_may_list("$centre or 1=1") && !dh_xfer_may_list(array($centre)), 'the centre check refuses the same');
	}
	catch (Throwable $e) {
		$ok = FALSE;
	}
	t_ok($ok, 'no database error from any of these');
});
$src = file_get_contents(__DIR__ . '/../dh_manageapp.module');
preg_match('/function _get_courses\(.*?\n}\n/s', $src, $m);
t_ok(!empty($m[0]) && strpos($m[0], 'c_center=$') === FALSE, 'the centre number is not pasted into the query');
t_done();
