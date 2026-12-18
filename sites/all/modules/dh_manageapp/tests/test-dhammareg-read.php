<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
echo "DhammaReg import: reading the files\n";
$dir = dreg_tmpdir();

t_eq(dh_dreg_date('May  9 2019 12:00AM'), '2019-05-09', 'a one-digit day with two spaces');
t_eq(dh_dreg_date('Dec 31 2020 12:00AM'), '2020-12-31', 'a two-digit day');
t_eq(dh_dreg_date(''), '', 'empty');
t_eq(dh_dreg_date('Feb 30 2019 12:00AM'), '', 'not a real date');
t_eq(dh_dreg_date('2019-05-09'), '', 'another format');

// A host, 3 people inside its Address1, and one more split over two rows; a repeated ID at the end.
$normal = array(dreg_student('ZZQ001'), dreg_student('ZZQ002', array('Address1' => 'Flat 2, "Shanti" \\ Lane', 'Comments' => "line one\r\nline two")));
$host = dreg_student('ZZQ010', array('Address1' => 'Host Road'));
$hidden = array(dreg_student('ZZQ011'), dreg_student('ZZQ012'), dreg_student('ZZQ013'));
$tail = dreg_student('ZZQ014', array('EmailAddress' => 'zzq014@example.invalid', 'LongCourseFlag' => '1'));
$rows = array_merge($normal, dreg_broken_rows($host, $hidden, $tail), array(dreg_student('ZZQ003'), dreg_student('ZZQ001')));
$st = dh_dreg_read_students(dreg_write_csv("$dir/students.csv", dreg_student_head(), $rows));
t_eq(count($st['people']), 8, '8 people: 3 plain + host + 3 hidden + 1 split');
t_eq($st['rebuilt'], 4, 'the 3 hidden people and the split one are rebuilt');
t_eq($st['skipped'], 0, 'nothing skipped');
t_eq($st['duplicates'], 1, 'the repeated ID is counted once as a duplicate');
t_eq($st['people']['ZZQ010']['Address1'], 'Host Road', 'the host keeps its own address');
t_eq($st['people']['ZZQ012']['LastName'], 'PZZQ012', 'a hidden person has their own columns');
t_eq($st['people']['ZZQ014']['EmailAddress'], 'zzq014@example.invalid', 'the split person gets the email from the next row');
t_eq($st['people']['ZZQ014']['LongCourseFlag'], '1', 'and the last column');
t_eq($st['people']['ZZQ002']['Address1'], 'Flat 2, "Shanti" \\ Lane', 'quotes and a backslash stay as they are');
t_eq($st['people']['ZZQ002']['Comments'], "line one\r\nline two", 'a comment keeps its line breaks');
t_ok(!array_key_exists('Mailcode', $st['people']['ZZQ001']), 'only the needed columns are kept');
t_eq(count($st['people']['ZZQ001']), 30, '30 columns per person');

// A broken record of another shape is skipped, never guessed.
$bad = dreg_broken_rows($host, $hidden, $tail);
$bad[1][30] = 'not empty';
$st2 = dh_dreg_read_students(dreg_write_csv("$dir/students2.csv", dreg_student_head(), array_merge($normal, $bad)));
t_eq($st2['skipped'], 2, 'a broken record of an unexpected shape is skipped, and so is its second row (it starts with an email, not an ID)');
t_eq(array_keys($st2['people']), array('ZZQ001', 'ZZQ002'), 'only the plain people are read; nobody is guessed out of it');

$threw = FALSE;
try { dh_dreg_read_students(dreg_write_csv("$dir/students3.csv", array_slice(dreg_student_head(), 0, 36), array())); }
catch (Exception $e) { $threw = strpos($e->getMessage(), 'LongCourseFlag') !== FALSE; }
t_ok($threw, 'a file without a needed column is refused');

$enr = array(
  dreg_enroll('ZZQ001', '10day', '2019-05-09', '2019-05-20'),
  dreg_enroll('ZZQ002', '10day', '2019-05-09', '2019-05-20', 'Left early', array('LeftEarlyReason' => 'health')),
  dreg_enroll('ZZQ003', '10day', '2019-05-09', '2019-05-20', 'No-Show'),
  dreg_enroll('ZZQ010', '10day', '2019-05-09', '2019-05-20', 'Cancel'),
  dreg_enroll('ZZQ099', '10day', '2019-05-09', '2019-05-20'),
  dreg_enroll('ZZQ011', '10day', '2019-05-09', '2019-05-20', 'Left early'),
  dreg_enroll('ZZQ011', '10day', '2019-05-09', '2019-05-20'),
  dreg_enroll('ZZQ012', '3DayOld', '2018-01-05', '2018-01-08', 'Completed', array('Sitting' => '0')),
  dreg_enroll('ZZQ013', '10day', '2019-05-09', '2019-05-20', 'Waitlist'),
  dreg_enroll('ZZQ014', '10day', '2019-05-09', '2019-05-20', 'Completed', array('CourseStartDate' => 'garbage')),
);
$e = dh_dreg_read_enrollments(dreg_write_csv("$dir/enroll.csv", dreg_enroll_head(), $enr));
t_eq(count($e), 10, 'every enrollment row is read');
t_eq($e[0]['start'] . ' ' . $e[0]['end'], '2019-05-09 2019-05-20', 'start and end dates');
t_ok(!array_key_exists('Ride', $e[0]) && !array_key_exists('CourseStartDate', $e[0]), 'only the needed columns are kept');
$sel = dh_dreg_select($e, $st['people']);
t_eq($sel['left_out'], array('no_show' => 1, 'cancel' => 1, 'other_status' => 1, 'no_person' => 1, 'bad_date' => 1, 'duplicate' => 1), 'rows left out, by reason');
t_eq(array_map(function ($r) { return $r['StudentId'] . ' ' . $r['EnrollStatus']; }, $sel['rows']),
  array('ZZQ012 Completed', 'ZZQ001 Completed', 'ZZQ002 Left early', 'ZZQ011 Completed'), 'sorted by start, course, ID; Completed wins over Left');
t_eq(dh_dreg_course_key($sel['rows'][1]), 'THA|10day|2019-05-09|2019-05-20', 'the course key');
t_eq(dh_dreg_app_key($sel['rows'][1]), 'ZZQ001|THA|10day|2019-05-09|2019-05-20', 'the application key');

$r = function ($id, $status, $type, $start) { return array('StudentId' => $id, 'EnrollStatus' => $status, 'CourseTypeId' => $type, 'LocationID' => 'THA', 'start' => $start, 'end' => $start); };
$l = dh_dreg_latest(array($r('A', 'Completed', '10day', '2016-01-01'), $r('A', 'Completed', 'DaySit', '2017-01-01'), $r('A', 'Left early', '10day', '2018-01-01'),
  $r('B', 'Left early', '10day', '2016-01-01'), $r('B', 'Left early', '3DayOld', '2017-01-01'), $r('C', 'Completed', 'DaySit', '2016-01-01')));
t_eq($l['A'], 'A|THA|10day|2016-01-01|2016-01-01', 'a completed course outside 1-Day wins over later 1-Day and Left rows');
t_eq($l['B'], 'B|THA|3DayOld|2017-01-01|2017-01-01', 'a person who only left: the latest Left row');
t_eq($l['C'], 'C|THA|DaySit|2016-01-01|2016-01-01', 'a person with only a 1-Day course: that row');
t_done();
