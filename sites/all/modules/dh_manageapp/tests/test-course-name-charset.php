<?php
// Course names with any letter (owner, 14 Dec 2026). The database function course_name() builds dh_course.c_name on every
// course save (triggers bi_dh_course / bu_dh_course): "<centre name> / <course title, or the type> / <year> / <dates>".
// It returned latin1, so a centre name or course title with a letter outside latin1 (ṭ, ā, Hindi, Gujarati...) made EVERY
// save of that course fail. On prod (centre "Dhamma Laṭṭhikā ...") this broke the AT Portal course list for all teachers,
// left new applications with no status, and stops a centre named "Dhamma Dhāma" from creating courses.
// Fix: deploy/2026-12-14-course-name-utf8mb4.sql (same function, utf8mb4, room for 255 letters).
// Checks: the function's character set; insert + update of a course at a centre with such letters; the AT count save the AT
// Portal course list does; the course Wait List switch a new application does; a Hindi course title; plain names unchanged;
// a long name not cut at 150; a title over 70 letters still cut at 70 as before. Made-up data in a transaction, rolled back.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-course-name-charset.php
require __DIR__ . '/lib.php';

$p = array();
foreach (db_query("select ifnull(PARAMETER_NAME, '(return)') n, DTD_IDENTIFIER t, CHARACTER_SET_NAME cs from information_schema.PARAMETERS
    where SPECIFIC_SCHEMA = database() and SPECIFIC_NAME = 'course_name'") as $r) $p[$r->n] = $r;
t_eq(isset($p['(return)']) ? $p['(return)']->cs : NULL, 'utf8mb4', 'F1 course_name() returns utf8mb4');
t_eq(isset($p['(return)']) ? $p['(return)']->t : NULL, 'varchar(255)', 'F2 course_name() returns up to 255 letters (the c_name column size)');
t_eq(isset($p['description']) ? $p['description']->cs . ' ' . $p['description']->t : NULL, 'utf8mb4 mediumtext', 'F3 the whole title goes in as utf8mb4 (the function cuts it at 70 letters: N8)');

// What course_name() makes, built here the same way: centre / title or type without " Course" / year / dates.
$expect = function ($course) {
  $c = db_query("select c.c_start, c.c_end, c.c_description, ce.c_name centre, td.td_val1 from dh_course c join dh_center ce on ce.c_id = c.c_center
    join dh_type_detail td on td.td_id = c.c_course_type where c.c_id = :c", array(':c' => $course))->fetchAssoc();
  $what = ((string) $c['c_description'] !== '') ? mb_substr($c['c_description'], 0, 70) : str_replace(' Course', '', $c['td_val1']);
  return $c['centre'] . ' / ' . $what . ' / ' . date('Y', strtotime($c['c_start'])) . ' / ' . date('jS-M', strtotime($c['c_start'])) . ' to ' . date('jS-M', strtotime($c['c_end']));
};
$name = function ($course) { return db_query("select c_name from dh_course where c_id = :c", array(':c' => $course))->fetchField(); };
// One check that must not stop the others: a database error is a FAIL with its message.
$try = function ($label, $fn) { try { $fn(); } catch (Throwable $e) { t_ok(FALSE, $label . ' (error: ' . substr($e->getMessage(), 0, 160) . ')'); } };

t_in_txn(function () use ($expect, $name, $try) {
  $ten = (int) db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '10-Day'")->fetchField();
  $special = t_make_centre();
  db_update('dh_center')->fields(array('c_name' => 'Zzqtest Laṭṭhikā Dhāma ' . mt_rand(1000, 9999)))->condition('c_id', $special)->execute();
  $plain = t_make_centre();

  $course = 0;
  $try('N1 a course can be created at a centre whose name has ṭ / ā', function () use (&$course, $special, $ten, $expect, $name) {
    $course = t_make_course(array('c_center' => $special, 'c_course_type' => $ten, 'c_description' => ''));
    t_eq($name($course), $expect($course), 'N1 a course can be created at a centre whose name has ṭ / ā, with the right name');
  });
  $try('N2 that course can be saved again', function () use (&$course) {
    db_update('dh_course')->fields(array('c_status_of' => 'Wait List'))->condition('c_id', $course)->execute();
    t_eq(db_query("select c_status_of from dh_course where c_id = :c", array(':c' => $course))->fetchField(), 'Wait List', 'N2 that course can be saved again');
  });
  $try('N3 AT Portal course list: the AT count is saved (check_at_requirement)', function () use (&$course) {
    $male = (int) db_query("select t_id from dh_teacher where t_gender = 'M' order by t_id limit 1")->fetchField();
    $ct = db_query("select * from dh_course_teacher order by ct_id desc limit 1")->fetchAssoc();
    unset($ct['ct_id']);
    db_insert('dh_course_teacher')->fields(array_merge($ct, array('ct_course' => $course, 'ct_teacher' => $male, 'ct_status' => 'Confirmed', 'ct_type' => 'Conducting', 'ct_group' => 1)))->execute();
    db_update('dh_course')->fields(array('c_at_m_conf' => 0, 'c_at_f_conf' => 0))->condition('c_id', $course)->execute();
    check_at_requirement($course, 'M');
    t_eq(db_query("select c_at_m_conf from dh_course where c_id = :c", array(':c' => $course))->fetchField(), '1', 'N3 AT Portal course list: the AT count is saved (check_at_requirement)');
  });
  $try('N4 a new application can switch the course to Wait List (dh_course_status_check)', function () use ($special, $ten) {
    $c2 = t_make_course(array('c_center' => $special, 'c_course_type' => $ten, 'c_description' => '', 'c_status_of' => 'Open', 'c_status_nf' => 'Open'));
    db_insert('dh_center_setting')->fields(array('cs_center' => $special, 'cs_course_config' => "[10-Day]\nWaitlist-Female = 1\n"))->execute();
    t_make_applicant($c2, array('a_gender' => 'F', 'a_status' => 'Received', 'a_attended' => 0));
    dh_course_status_check($special, '10-Day', 'F', $c2);
    t_eq(db_query("select concat(c_status_of, ' / ', c_status_nf) from dh_course where c_id = :c", array(':c' => $c2))->fetchField(), 'Wait List / Wait List',
      'N4 a new application can switch the course to Wait List (dh_course_status_check)');
  });
  $try('N5 a Hindi course title works and is used in the name', function () use ($plain, $ten, $expect, $name) {
    $c3 = t_make_course(array('c_center' => $plain, 'c_course_type' => $ten, 'c_description' => 'दस दिवसीय शिविर'));
    t_eq($name($c3), $expect($c3), 'N5 a Hindi course title works and is used in the name');
  });
  $try('N6 plain centre, no title: name as before', function () use ($plain, $ten, $expect, $name) {
    $c4 = t_make_course(array('c_center' => $plain, 'c_course_type' => $ten, 'c_description' => ''));
    t_ok(strpos($name($c4), ' / 10 Day / ') !== FALSE, 'N6a plain centre, no title: the type shows without " Course"');
    t_eq($name($c4), $expect($c4), 'N6 plain centre, no title: name as before');
  });
  $try('N7 a long name (over 150 letters) is saved whole', function () use ($special, $ten, $expect, $name) {
    db_update('dh_center')->fields(array('c_name' => 'Zzqtest Dhāma ' . str_repeat('Vipassanā ', 8)))->condition('c_id', $special)->execute();
    $c5 = t_make_course(array('c_center' => $special, 'c_course_type' => $ten, 'c_description' => str_repeat('Satipaṭṭhāna ', 5) . 'Sutta Course'));
    t_ok(mb_strlen($expect($c5)) > 150, 'N7a the made-up name is longer than 150 letters (' . mb_strlen($expect($c5)) . ')');
    t_eq($name($c5), $expect($c5), 'N7 a long name (over 150 letters) is saved whole');
  });
  $try('N8 a title over 70 letters is still cut at 70 in the name (as before)', function () use ($plain, $ten, $expect, $name) {
    $long = str_repeat('Long course title ', 6);
    $c6 = t_make_course(array('c_center' => $plain, 'c_course_type' => $ten, 'c_description' => $long));
    t_ok(strpos($name($c6), mb_substr($long, 0, 70) . ' / ') !== FALSE && strpos($name($c6), $long) === FALSE, 'N8 a title over 70 letters is still cut at 70 in the name (as before)');
    t_eq($name($c6), $expect($c6), 'N8b the whole name as before');
  });
});
t_done();
