<?php
/* One-time import of Dhamma Thali's DhammaReg history into DIPI.
   Design: "Dhamma Thali DhammaReg import — Design" (private doc, approved by the owner 18 Dec 2026).
   NOT included by the module: only deploy/2026-12-dhammareg-import.php and the tests load it (like inc/student-restore.inc).
   Sends nothing: no letter function is called here; the student sync runs with mail off, and every
   imported application is already dated as mailed (a_attended_mail). */

define('DH_DREG_SOURCE', 'DhammaReg');
define('DH_DREG_CENTRE', 394);

/* ---------- Reading the two DhammaReg files ---------- */

/* The columns the import uses (fewer columns = less memory: the students file has 50,000 people). */
function dh_dreg_student_columns()
{
	return array('StudentId', 'Gender', 'Birthdate', 'FirstName', 'LastName', 'Address1', 'Address2', 'City', 'State', 'Postal code',
		'HomePhone', 'WorkPhone', 'CellPhone', 'EmailAddress', 'NativeLanguage', 'FirstCourse', 'LastCourse', 'NumberSat', 'NumberServed',
		'Occupation', 'Comments', 'ParentName', 'NumberSatChildTeen', 'NumberServedChildTeen', 'CountryCode', 'NativeCountryCode',
		'OtherIDNumber', 'MonkNunFlag', 'SatipatthanaFlag', 'LongCourseFlag');
}

function dh_dreg_enrollment_columns()
{
	return array('LocationID', 'CourseTypeId', 'CourseStartDate', 'CourseEndDate', 'StudentId', 'Sitting', 'PartTime', 'EnrollStatus',
		'WillingToServe', 'Gender', 'OldStudent', 'LeftEarlyReason');
}

/* Opens a CSV file and reads its header. Returns array(handle, header). A UTF-8 BOM is removed. Rows are read
   with dh_dreg_csv_next(): the escape character is chr(1), a character the files never hold, so a backslash
   stays plain text (PHP 7.3 refuses an empty escape). A file without every needed column is refused. */
function dh_dreg_csv_open($path, $need)
{
	$fh = @fopen($path, 'r');
	if (!$fh)
		throw new Exception('Cannot open the file ' . basename($path));
	if (fread($fh, 3) !== "\xEF\xBB\xBF")
		rewind($fh);
	$head = fgetcsv($fh, 0, ',', '"', chr(1));
	$head = $head ? array_map('trim', $head) : array();
	$missing = array_diff($need, $head);
	if ($missing)
		throw new Exception(basename($path) . ' has no column ' . implode(', ', $missing));
	return array($fh, $head);
}

/* The next row as a list of strings, FALSE at the end. Blank lines are skipped. */
function dh_dreg_csv_next($fh)
{
	while (($r = fgetcsv($fh, 0, ',', '"', chr(1))) !== FALSE)
		if ($r !== array(NULL))
			return $r;
	return FALSE;
}

/* A DhammaReg date such as 'May  9 2019 12:00AM' as 'Y-m-d'; '' when empty or not a real date. */
function dh_dreg_date($v)
{
	$v = preg_replace('/\s+/', ' ', trim((string) $v));
	if ($v === '')
		return '';
	$d = DateTime::createFromFormat('!M j Y g:iA', $v);
	$e = DateTime::getLastErrors();
	if (!$d || ($e && ($e['warning_count'] || $e['error_count'])))
		return '';
	return $d->format('Y-m-d');
}

/* The wanted columns of one row (list of strings in header order), keyed by name, every value trimmed. */
function dh_dreg_row($r, $want)
{
	$p = array();
	foreach ($want as $col => $i)
		$p[$col] = isset($r[$i]) ? trim($r[$i]) : '';
	return $p;
}

/* The people of the students file, keyed by StudentId: array('people', 'rebuilt', 'skipped', 'duplicates').
   One broken record holds other people inside its Address1, one per line, columns split by TABs:
   line 0 = the rest of this record from Address1 on; each middle line = one whole person; the last line =
   the first columns of one more person plus a broken piece, and that person's other columns are the first
   fields of the next CSV row. A record of any other shape is skipped and counted, never guessed (its next row then
   starts with a non-ID value and is skipped too). */
function dh_dreg_read_students($path)
{
	list($fh, $head) = dh_dreg_csv_open($path, dh_dreg_student_columns());
	$want = array_intersect_key(array_flip($head), array_flip(dh_dreg_student_columns()));
	$n = count($head);
	$a1 = array_search('Address1', $head);
	$out = array('people' => array(), 'rebuilt' => 0, 'skipped' => 0, 'duplicates' => 0);
	$add = function ($r, $rebuilt) use ($want, $n, &$out) {
		if (count($r) != $n || !preg_match('/^[A-Za-z0-9]+$/', trim($r[0])))     // a DhammaReg ID is letters and digits only
		{
			$out['skipped']++;
			return;
		}
		$p = dh_dreg_row($r, $want);
		if (isset($out['people'][$p['StudentId']]))
		{
			$out['duplicates']++;
			return;
		}
		$out['people'][$p['StudentId']] = $p;
		if ($rebuilt)
			$out['rebuilt']++;
	};
	$next = dh_dreg_csv_next($fh);
	while (($r = $next) !== FALSE)
	{
		$next = dh_dreg_csv_next($fh);
		if (strpos(implode('', $r), "\t") === FALSE)
		{
			$add($r, FALSE);
			continue;
		}
		$lines = preg_split('/\r\n|\n|\r/', isset($r[$a1]) ? $r[$a1] : '');
		$first = explode("\t", $lines[0]);
		$last = explode("\t", $lines[count($lines) - 1]);
		$tail = count($last) - 1;                                  // whole columns of the last person in the last line
		$ok = count($r) == $n && count($lines) >= 2 && count($first) == $n - $a1 && $tail > 0 && $tail < $n
			&& $next !== FALSE && count($next) == $n
			&& implode('', array_slice($r, $a1 + 1)) === '' && implode('', array_slice($next, $n - $tail)) === '';
		for ($k = 1; $ok && $k < count($lines) - 1; $k++)
			if (count(explode("\t", $lines[$k])) != $n)
				$ok = FALSE;
		if (!$ok)
		{
			$out['skipped']++;
			continue;
		}
		$add(array_merge(array_slice($r, 0, $a1), $first), FALSE);
		for ($k = 1; $k < count($lines) - 1; $k++)
			$add(explode("\t", $lines[$k]), TRUE);
		$add(array_merge(array_slice($last, 0, $tail), array_slice($next, 0, $n - $tail)), TRUE);
		$next = dh_dreg_csv_next($fh);                             // the row just used was the end of the last person
	}
	fclose($fh);
	return $out;
}

/* The enrollments file: the wanted columns of each row, plus 'start' and 'end' as Y-m-d ('' when not a date). */
function dh_dreg_read_enrollments($path)
{
	list($fh, $head) = dh_dreg_csv_open($path, dh_dreg_enrollment_columns());
	$want = array_intersect_key(array_flip($head), array_flip(dh_dreg_enrollment_columns()));
	$out = array();
	while (($r = dh_dreg_csv_next($fh)) !== FALSE)
	{
		$e = dh_dreg_row($r, $want);
		$e['start'] = dh_dreg_date($e['CourseStartDate']);
		$e['end'] = dh_dreg_date($e['CourseEndDate']);
		unset($e['CourseStartDate'], $e['CourseEndDate']);
		$out[] = $e;
	}
	fclose($fh);
	return $out;
}

/* One old course: location, type, start, end. */
function dh_dreg_course_key($e)
{
	return $e['LocationID'] . '|' . $e['CourseTypeId'] . '|' . $e['start'] . '|' . $e['end'];
}

/* One person in one old course. */
function dh_dreg_app_key($e)
{
	return $e['StudentId'] . '|' . dh_dreg_course_key($e);
}

/* The rows to import: Completed and Left early, person in the students file, readable dates, one row per
   person per course (a Completed row wins over a Left one). array('rows' => sorted by start, course key and
   StudentId, 'left_out' => counts per reason). */
function dh_dreg_select($enr, $people)
{
	$left_out = array_fill_keys(array('no_show', 'cancel', 'other_status', 'no_person', 'bad_date', 'duplicate'), 0);
	$keep = array();
	foreach ($enr as $e)
	{
		$s = $e['EnrollStatus'];
		if ($s === 'No-Show') { $left_out['no_show']++; continue; }
		if ($s === 'Cancel') { $left_out['cancel']++; continue; }
		if ($s !== 'Completed' && $s !== 'Left early') { $left_out['other_status']++; continue; }
		if (!isset($people[$e['StudentId']])) { $left_out['no_person']++; continue; }
		if ($e['start'] === '' || $e['end'] === '') { $left_out['bad_date']++; continue; }
		$k = dh_dreg_app_key($e);
		if (isset($keep[$k]))
		{
			$left_out['duplicate']++;
			if ($s === 'Completed')
				$keep[$k] = $e;
			continue;
		}
		$keep[$k] = $e;
	}
	$rows = array_values($keep);
	usort($rows, function ($a, $b) {
		$c = strcmp($a['start'], $b['start']);
		if (!$c) $c = strcmp(dh_dreg_course_key($a), dh_dreg_course_key($b));
		return $c ? $c : strcmp($a['StudentId'], $b['StudentId']);
	});
	return array('rows' => $rows, 'left_out' => $left_out);
}

/* StudentId => app key of the row that carries the person's old-student counts and staff comment: the latest
   Completed row outside a 1-Day course, else the latest Completed row, else the latest Left row. */
function dh_dreg_latest($rows)
{
	$best = array();
	foreach ($rows as $e)                                          // rows are sorted by start: a later row of the same rank wins
	{
		$rank = $e['EnrollStatus'] === 'Completed' ? ($e['CourseTypeId'] === 'DaySit' ? 2 : 3) : 1;
		$id = $e['StudentId'];
		if (!isset($best[$id]) || $rank >= $best[$id][0])
			$best[$id] = array($rank, dh_dreg_app_key($e));
	}
	$out = array();
	foreach ($best as $id => $b)
		$out[$id] = $b[1];
	return $out;
}
