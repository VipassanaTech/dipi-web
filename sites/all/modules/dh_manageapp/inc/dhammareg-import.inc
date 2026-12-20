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

/* ---------- Mapping DhammaReg values to DIPI values ---------- */

/* DhammaReg course type code => DIPI course type (td_key). A code not listed here is refused. */
function dh_dreg_type_map()
{
	return array('10day' => '10-Day', '3DayOld' => '3-DayOSC', 'Sati' => 'Satipatthana', 'Work' => 'ServicePeriod',
		'7dayTeen' => '7-DayTeen', 'Teen' => '7-DayTeen', '20day' => '20-DayOSC', '30day' => '30-DayOSC', '45day' => '45-DayOSC',
		'SPC10' => '10-DaySpecial', 'ChildCours' => 'Child-Teen', 'ChildTeen' => 'Child-Teen', '2DayOld' => '2-DayOSC',
		'DaySit' => '1-DayOSC', 'OSProgram' => 'Other');
}

/* array('td_id', 'td_key', 'description') for a DhammaReg code, or NULL when the code is not in the map.
   description = the DhammaReg code for type Other (DIPI then titles the course with it), else NULL. */
function dh_dreg_course_type($code)
{
	static $ids = NULL;
	if ($ids === NULL)                                         // two rows share a key (Satipatthana: 41 'STP Course' 8 days, 76 'STP-9'):
		$ids = db_query("select td_key, td_id from dh_type_detail where td_type = 'COURSE-TYPE' order by td_id desc")->fetchAllKeyed(); // the lowest id wins
	$map = dh_dreg_type_map();
	if (!isset($map[$code]) || !isset($ids[$map[$code]]))
		return NULL;
	return array('td_id' => (int) $ids[$map[$code]], 'td_key' => $map[$code], 'description' => $map[$code] === 'Other' ? $code : NULL);
}

/* array('code', 'isd', 'nationality') of a 2-letter country code; code '' and isd 0 when DIPI does not know it. */
function dh_dreg_country($code)
{
	static $c = array();
	$code = strtoupper(trim((string) $code));
	if (!isset($c[$code]))
	{
		$r = $code === '' ? FALSE : db_query('select c_code, c_isd_code, c_nationality from dh_country where c_code = :c', array(':c' => $code))->fetchAssoc();
		$c[$code] = $r ? array('code' => $r['c_code'], 'isd' => (int) preg_replace('/\D/', '', (string) $r['c_isd_code']), 'nationality' => (string) $r['c_nationality'])
			: array('code' => '', 'isd' => 0, 'nationality' => '');
	}
	return $c[$code];
}

/* The state code when DIPI has it for that country, else ''. */
function dh_dreg_state($country, $code)
{
	static $s = array();
	$code = strtoupper(trim((string) $code));
	$k = $country . '|' . $code;
	if (!isset($s[$k]))
		$s[$k] = ($country !== '' && $code !== '' && db_query('select 1 from dh_state where s_country = :c and s_code = :s limit 1',
			array(':c' => $country, ':s' => $code))->fetchField()) ? $code : '';
	return $s[$k];
}

/* array('id' => DIPI city id or NULL, 'how' => 'name' | 'pin' | 'text'). By name in that country and state
   (exactly one city), else in India by a 6-digit PIN that belongs to exactly one city. Never adds a city. */
function dh_dreg_city($country, $state, $name, $pin)
{
	static $c = array();
	$name = trim((string) $name);
	$pin = preg_replace('/\s+/', '', (string) $pin);
	$k = $country . '|' . $state . '|' . mb_strtolower($name) . '|' . $pin;
	if (isset($c[$k]))
		return $c[$k];
	$r = array('id' => NULL, 'how' => 'text');
	if ($country !== '' && $state !== '' && $name !== '')
	{
		$ids = db_query('select c_id from dh_city where c_country = :co and c_state = :s and c_name = :n limit 2',
			array(':co' => $country, ':s' => $state, ':n' => $name))->fetchCol();
		if (count($ids) == 1)
			$r = array('id' => (int) $ids[0], 'how' => 'name');
	}
	if ($r['id'] === NULL && $country === 'IN' && preg_match('/^[1-9][0-9]{5}$/', $pin))
	{
		$ids = db_query('select distinct pc_city from dh_pin_code where pc_pin = :p and pc_city > 0 limit 2', array(':p' => $pin))->fetchCol();
		if (count($ids) == 1)
			$r = array('id' => (int) $ids[0], 'how' => 'pin');
	}
	return $c[$k] = $r;
}

/* The mobile as DIPI keeps it: array(ISD code or NULL, digits). Only the first number of the value is kept.
   12 digits starting 91 = India: (91, last 10). 11 digits starting 0: the 0 is dropped. A number written
   with + or longer than 10 digits that starts with the person's ISD code loses that code. At most 18 digits. */
function dh_dreg_mobile($v, $isd)
{
	$parts = preg_split('/[,;\/|]/', trim((string) $v));
	$first = trim($parts[0]);
	$plus = substr($first, 0, 1) === '+';
	$d = preg_replace('/\D/', '', $first);
	if (strlen($d) > 13)                                           // two numbers with only spaces between them: keep the first
	{
		$d = '';
		foreach (preg_split('/\s+/', $first) as $t)
		{
			$d .= preg_replace('/\D/', '', $t);
			if (strlen($d) >= 10)
				break;
		}
	}
	if ($d === '')
		return array(NULL, '');
	if (strlen($d) == 12 && substr($d, 0, 2) === '91')
		return array(91, substr($d, 2));
	if (strlen($d) == 11 && $d[0] === '0')
		$d = substr($d, 1);
	$code = (string) $isd;
	if ($isd && ($plus || strlen($d) > 10) && strpos($d, $code) === 0 && strlen($d) - strlen($code) >= 6)
		$d = substr($d, strlen($code));
	return array($isd ? (int) $isd : NULL, substr($d, 0, 18));
}

/* array('a_aadhar', 'a_passport') from OtherIDNumber. In India: an Aadhaar that passes DIPI's own check.
   Outside India: 6 to 9 letters and digits, with at least one of each, not a junk value. Anything else: left out. */
function dh_dreg_ids($v, $country)
{
	$s = dh_id_clean($v);
	$none = array('a_aadhar' => '', 'a_passport' => '');
	if ($s === '')
		return $none;
	if ($country === 'IN')
		return dh_aadhaar_valid($s) ? array('a_aadhar' => $s, 'a_passport' => '') : $none;
	if (preg_match('/^(?=.*[0-9])(?=.*[A-Z])[A-Z0-9]{6,9}$/', $s) && !dh_id_is_junk('passport', $s))
		return array('a_aadhar' => '', 'a_passport' => $s);
	return $none;
}

/* DIPI's language name of a DhammaReg language code ('HI', 'hi_' => 'Hindi'); '' when unknown. */
function dh_dreg_language($code)
{
	static $l = NULL;
	if ($l === NULL)
		$l = db_query('select l_code, l_name from dh_languages')->fetchAllKeyed();
	$c = strtolower(preg_replace('/[^A-Za-z]/', '', (string) $code));
	return ($c !== '' && isset($l[$c])) ? $l[$c] : '';
}

/* array(year, month, day) of a DhammaReg course code such as '2019/05/19-THA-10day-AM2' or '2004/11-Dhamma-Thali';
   NULL for each part that is missing or not real. */
function dh_dreg_code_ymd($code)
{
	$y = $m = $d = NULL;
	if (preg_match('#^(\d{4})(?:/(\d{1,2}))?(?:/(\d{1,2}))?#', trim((string) $code), $x))
	{
		$y = (int) $x[1];
		if (!empty($x[2]) && (int) $x[2] >= 1 && (int) $x[2] <= 12)
		{
			$m = (int) $x[2];
			if (!empty($x[3]) && checkdate($m, (int) $x[3], $y))
				$d = (int) $x[3];
		}
	}
	return array($y, $m, $d);
}

/* Status names DIPI uses for Attended and Left (COURSE-SYSTEM-STATUS). */
function dh_dreg_status($key)
{
	static $s = NULL;
	if ($s === NULL)
		$s = db_query("select td_key, td_val1 from dh_type_detail where td_type = 'COURSE-SYSTEM-STATUS' and td_key in ('STATUS-ATTENDED', 'STATUS-LEFT')")->fetchAllKeyed();
	return $s[$key];
}

/* The rows of one imported enrollment row $e of person $p: array('a' => dh_applicant, 'aa' => dh_applicant_attended,
   'ae' => dh_applicant_extra, 'city' => 'name' | 'pin' | 'text'). Values are cut to fit later by dh_dreg_insert_application(). */
function dh_dreg_applicant($e, $p, $course_id, $centre, $uid)
{
	$left = $e['EnrollStatus'] === 'Left early';
	$sevak = (string) $e['Sitting'] === '0';
	$co = dh_dreg_country($p['CountryCode']);
	$state = dh_dreg_state($co['code'], $p['State']);
	$city = dh_dreg_city($co['code'], $state, $p['City'], $p['Postal code']);
	list($mob_country, $mobile) = dh_dreg_mobile($p['CellPhone'], $co['isd']);
	$ids = dh_dreg_ids($p['OtherIDNumber'], $co['code']);
	$dob = dh_dreg_date($p['Birthdate']);
	$gender = in_array($p['Gender'], array('M', 'F'), TRUE) ? $p['Gender'] : (in_array($e['Gender'], array('M', 'F'), TRUE) ? $e['Gender'] : '');
	$a = array('a_center' => (int) $centre, 'a_course' => (int) $course_id, 'a_type' => $sevak ? 'Sevak' : 'Student',
		'a_f_name' => $p['FirstName'], 'a_m_name' => '', 'a_l_name' => in_array($p['LastName'], array('.', '-'), TRUE) ? '' : $p['LastName'],
		'a_gender' => $gender, 'a_dob' => dh_dob_known($dob) ? $dob : NULL, 'a_email' => $p['EmailAddress'],
		'a_mob_country' => $mob_country, 'a_phone_mobile' => $mobile,
		'a_phone_home' => mb_substr($p['HomePhone'], 0, 20), 'a_phone_office' => mb_substr($p['WorkPhone'], 0, 20),
		'a_address' => implode(', ', array_filter(array($p['Address1'], $p['Address2']), 'strlen')),
		'a_city' => $city['id'], 'a_city_str' => $p['City'], 'a_state' => $state, 'a_country' => $co['code'], 'a_zip' => $p['Postal code'],
		'a_occupation' => $p['Occupation'], 'a_lang_1' => dh_dreg_language($p['NativeLanguage']),
		'a_aadhar' => $ids['a_aadhar'], 'a_passport' => $ids['a_passport'], 'a_pancard' => '', 'a_voter_id' => '',
		'a_monk' => $p['MonkNunFlag'] === '1' ? 1 : 0, 'a_willing_to_serve' => $e['WillingToServe'] === '1' ? 1 : 0,
		'a_emergency_name' => $p['ParentName'], 'a_emergency_relation' => $p['ParentName'] !== '' ? 'Parent' : '',
		'a_old' => ($sevak || $e['OldStudent'] === '1') ? 1 : 0,
		'a_status' => dh_dreg_status($left ? 'STATUS-LEFT' : 'STATUS-ATTENDED'), 'a_attended' => $left ? 0 : 1,
		'a_attended_mail' => $e['end'] . ' 00:00:00', 'a_created' => $e['start'] . ' 00:00:00', 'a_created_by' => (int) $uid, 'a_updated_by' => (int) $uid,
		'a_source' => DH_DREG_SOURCE, 'a_source_id' => $p['StudentId'], 'a_internal_note' => $e['PartTime'] === '1' ? 'Part-time (DhammaReg)' : '');
	$aa = array('aa_group' => 1, 'aa_left' => $left ? 1 : 0, 'aa_left_on' => NULL,
		'aa_left_comment' => $left ? 'Left early (DhammaReg)' . ($e['LeftEarlyReason'] !== '' ? ': ' . $e['LeftEarlyReason'] : '') : NULL,
		'aa_created_by' => (int) $uid, 'aa_updated_by' => (int) $uid);
	$nat = dh_dreg_country($p['NativeCountryCode']);
	$ae = array('ae_nationality' => $nat['nationality'], 'ae_created_by' => (int) $uid, 'ae_updated_by' => (int) $uid);
	return array('a' => $a, 'aa' => $aa, 'ae' => $ae, 'city' => $city['how']);
}

/* The old-student section (dh_applicant_course) of a person's latest imported application: the person's DhammaReg totals. */
function dh_dreg_old_student($p, $uid)
{
	$n = function ($v) { return max(0, min(9999, (int) $v)); };
	list($fy, $fm, $fd) = dh_dreg_code_ymd($p['FirstCourse']);
	list($ly, $lm, $ld) = dh_dreg_code_ymd($p['LastCourse']);
	$stp = $p['SatipatthanaFlag'] === '1';
	$long = $p['LongCourseFlag'] === '1';
	return array('ac_10d' => $n($p['NumberSat']), 'ac_service' => $n($p['NumberServed']), 'ac_teen' => $n($p['NumberSatChildTeen']),
		'ac_stp' => $stp ? 1 : 0, 'ac_20d' => $long ? 1 : 0,
		'ac_first_year' => $fy, 'ac_first_month' => $fm, 'ac_first_day' => $fd, 'ac_first_location_str' => $p['FirstCourse'],
		'ac_last_year' => $ly, 'ac_last_month' => $lm, 'ac_last_day' => $ld, 'ac_last_location_str' => $p['LastCourse'],
		'ac_comment' => sprintf('DhammaReg totals: sat %d, served %d, children/teen sat %d, served %d; Satipatthana %s; long course %s',
			$n($p['NumberSat']), $n($p['NumberServed']), $n($p['NumberSatChildTeen']), $n($p['NumberServedChildTeen']), $stp ? 'yes' : 'no', $long ? 'yes' : 'no'),
		'ac_created_by' => (int) $uid, 'ac_updated_by' => (int) $uid);
}

/* A staff comment as a review comment: plain text made safe, line breaks kept. */
function dh_dreg_review_html($c)
{
	return '<p><strong>From DhammaReg (old system):</strong><br>' . nl2br(check_plain(trim($c)), FALSE) . '</p>';
}

/* ---------- Student records ---------- */

/* The sync's letter function during the import: a letter must never be sent, so any try is an error. */
function dh_dreg_no_mail($type, $a_id, $event)
{
	throw new Exception('The DhammaReg import never sends letters');
}

/* The course already has its DhammaReg student-record note (written only when its sync had no errors). */
function dh_dreg_course_synced($cid)
{
	return (bool) db_query("select 1 from dh_course_log where crl_course = :c and crl_field = 'finalize_summary' and crl_new like 'DhammaReg import %' limit 1",
		array(':c' => $cid))->fetchField();
}

/* Student records for one imported course through DIPI's own sync: email off, everyone dated as mailed, no files,
   existing students only get empty boxes filled (fill_only). New students get the DhammaReg mark. A 1-Day course
   gets no student records (like every 1-Day course in DIPI), only its note. Returns the sync counts + students_new. */
function dh_dreg_sync_course($cid, $batch, $uid, $mail_fn)
{
	$s = array('students' => 0, 'students_new' => 0, 'errors' => 0, 'mail_failed' => 0, 'emails' => 0);
	if (!lock_acquire(dh_finalize_lock_name($cid), 3600))
		throw new Exception("Course $cid is being finalized right now");
	try
	{
		$key = db_query('select td.td_key from dh_course c join dh_type_detail td on td.td_id = c.c_course_type where c.c_id = :c', array(':c' => $cid))->fetchField();
		if ($key === '1-DayOSC')
		{
			dh_course_log_note($cid, 'finalize_summary', "DhammaReg import $batch (no emails): a 1-Day course, no student records", $uid);
			return $s;
		}
		$s = dh_course_sync($cid, array('mail' => FALSE, 'mark_mailed' => TRUE, 'fill_only' => TRUE, 'files' => 'none',
			'batch' => $batch, 'uid' => $uid, 'mail_fn' => $mail_fn));
		$s['students_new'] = (int) db_query("update dh_student set from_migration_script = 'DhammaReg' where s_id in
			(select sl_student from dh_student_log where sl_batch = :b and sl_course = :c and sl_action = 'created')",
			array(':b' => $batch, ':c' => $cid), array('return' => Database::RETURN_AFFECTED));
		if (!$s['errors'] && !$s['mail_failed'] && !$s['emails'])
			dh_course_log_note($cid, 'finalize_summary', "DhammaReg import $batch (no emails): " . dh_course_sync_summary_text($s), $uid);
		return $s;
	}
	finally
	{
		lock_release(dh_finalize_lock_name($cid));
	}
}

/* ---------- Writing: courses and applications ---------- */

/* The row id an earlier DhammaReg run logged for (table, key), or 0. */
function dh_dreg_logged($table, $key)
{
	return (int) db_query('select il_row from dh_import_log where il_source = :s and il_table = :t and il_key = :k',
		array(':s' => DH_DREG_SOURCE, ':t' => $table, ':k' => $key))->fetchField();
}

function dh_dreg_log($batch, $table, $row, $key)
{
	db_insert('dh_import_log')->fields(array('il_source' => DH_DREG_SOURCE, 'il_batch' => $batch, 'il_table' => $table,
		'il_row' => (int) $row, 'il_key' => $key, 'il_created' => date('Y-m-d H:i:s')))->execute();
}

/* A DIPI course at the centre, not deleted and not from DhammaReg, of the same type and starting or ending on the
   same day: its id, else 0. Such an old course is refused (staff decide), never merged. */
function dh_dreg_clash($centre, $td_id, $start, $end)
{
	return (int) db_query("select c_id from dh_course where c_center = :ce and c_course_type = :t and ifnull(c_deleted, 0) = 0
		and (c_start = :s or c_end = :e) and ifnull(from_migration, 'No') <> 'DhammaReg' order by c_id limit 1",
		array(':ce' => (int) $centre, ':t' => (int) $td_id, ':s' => $start, ':e' => $end))->fetchField();
}

/* A new finalized course for one old course. c_processed 1 keeps it away from the dhamma.org push (domain-dipi
   event.php picks c_processed -9..0) and the Dana donor job; c_finalize_mail 0 and c_finalize_requested 0: no finalize. */
function dh_dreg_insert_course($centre, $type, $e, $batch, $uid)
{
	$id = (int) db_insert('dh_course')->fields(array('c_center' => (int) $centre, 'c_course_type' => $type['td_id'],
		'c_start' => $e['start'], 'c_end' => $e['end'], 'c_description' => $type['description'], 'c_comments' => 'DhammaReg import ' . $batch,
		'c_status_om' => 'Closed', 'c_status_of' => 'Closed', 'c_status_nm' => 'Closed', 'c_status_nf' => 'Closed',
		'c_status_svr_m' => 'Closed', 'c_status_svr_f' => 'Closed', 'c_status' => 'Closed',
		'c_finalized' => 1, 'c_finalized_tstamp' => $e['end'] . ' 00:00:00', 'c_processed' => 1, 'c_finalize_requested' => 0, 'c_finalize_mail' => 0,
		'c_deleted' => 0, 'c_cancelled' => 0, 'c_list_only' => 0, 'c_created_by' => (int) $uid, 'from_migration' => DH_DREG_SOURCE))->execute();
	dh_dreg_log($batch, 'dh_course', $id, dh_dreg_course_key($e));
	return $id;
}

/* One imported application with its rows ($x from dh_dreg_applicant(), plus 'ac' and 'review' on the person's latest row).
   Every row is logged under the application key; the review under the old StudentId (one review per person, ever). */
function dh_dreg_insert_application($x, $key, $batch, $uid)
{
	$tables = array('a' => 'dh_applicant', 'aa' => 'dh_applicant_attended', 'ae' => 'dh_applicant_extra', 'ac' => 'dh_applicant_course');
	foreach ($tables as $k => $t)
		if (isset($x[$k]))
			dh_finalize_fit($t, $x[$k], $key);
	// dh_applicant_extra.ae_updated has a zero-date default that strict mode refuses; DIPI's own saves always set it.
	if (isset($x['ae']))
		$x['ae'] += array('ae_updated' => date('Y-m-d H:i:s'));
	$a_id = (int) db_insert('dh_applicant')->fields($x['a'])->execute();
	dh_dreg_log($batch, 'dh_applicant', $a_id, $key);
	foreach (array('aa' => 'aa_applicant', 'ae' => 'ae_applicant', 'ac' => 'ac_applicant') as $k => $col)
		if (isset($x[$k]))
		{
			$id = (int) db_insert($tables[$k])->fields($x[$k] + array($col => $a_id))->execute();
			dh_dreg_log($batch, $tables[$k], $id, $key);
		}
	if (!empty($x['review']))
	{
		$id = (int) db_insert('dh_applicant_reviews')->fields(array('ar_applicant' => $a_id, 'ar_review' => $x['review'], 'ar_user' => (int) $uid,
			'ar_created' => date('Y-m-d H:i:s'), 'ar_center' => (int) $x['a']['a_center']))->execute();
		dh_dreg_log($batch, 'dh_applicant_reviews', $id, $x['a']['a_source_id']);
	}
	return $a_id;
}

/* The stop line for the screen (class and SQLSTATE only: a database message can echo a name or an ID number);
   the full message goes to the log, type DhammaRegImport. */
function dh_dreg_stop($opts, $ck, $what, $t)
{
	$code = ($t instanceof PDOException) ? ' (SQLSTATE ' . (isset($t->errorInfo[0]) ? $t->errorInfo[0] : $t->getCode()) . ')' : '';
	try
	{
		call_user_func($opts['log_fn'], 'DhammaRegImport', 'Batch @b, @k, @w: @m', array('@b' => $opts['batch'], '@k' => $ck, '@w' => $what, '@m' => $t->getMessage()), WATCHDOG_ERROR);
	}
	catch (Throwable $w)
	{
	}
	return "$ck: $what stopped with " . get_class($t) . "$code; the full message is in the Recent log messages (type DhammaRegImport); "
		. "fix the cause, then run again with --apply --resume={$opts['batch']}";
}

/* The import. $sel = dh_dreg_select(), $people = dh_dreg_read_students()['people'].
   opts: centre, apply (FALSE = dry run: writes nothing), batch ('dreg-YYYYMMDD-HHMMSS', needed to apply), uid,
   out (callable, one line per course), tick (callable run before each course; FALSE stops), limit (first N courses),
   mail_fn (the sync's letter function; it must never be called), log_fn.
   Apply: each course and its new applications go in one transaction, then the course's student records.
   Stops at the first failure (summary 'stopped'). Refused courses are listed and skipped. */
function dh_dreg_import($sel, $people, $opts = array())
{
	$opts += array('centre' => DH_DREG_CENTRE, 'apply' => FALSE, 'batch' => '', 'uid' => dh_system_uid(), 'out' => NULL, 'tick' => NULL,
		'limit' => 0, 'mail_fn' => 'dh_dreg_no_mail', 'log_fn' => 'watchdog');
	if ($opts['apply'] && !preg_match('/^dreg-\d{8}-\d{6}$/', $opts['batch']))
		throw new Exception('An apply needs a batch id like dreg-20261218-230000');
	$say = $opts['out'] ? $opts['out'] : function ($line) { };
	$sum = array_fill_keys(array('courses', 'courses_new', 'courses_reused', 'courses_refused', 'applications_new', 'applications_done',
		'attended', 'left', 'reviews', 'old_rows', 'aadhar', 'passport', 'city_name', 'city_pin', 'city_text', 'people_linked', 'people_new',
		'courses_synced', 'students', 'students_new'), 0);
	$sum += array('refused' => array(), 'unknown_types' => array(), 'stopped' => '');
	$latest = dh_dreg_latest($sel['rows']);
	$courses = array();
	foreach ($sel['rows'] as $e)
		$courses[dh_dreg_course_key($e)][] = $e;
	$sum['courses'] = count($courses);
	$n = 0;
	foreach ($courses as $ck => $rows)
	{
		if ($opts['limit'] && $n >= $opts['limit'])
			break;
		$n++;
		if ($opts['tick'] && call_user_func($opts['tick']) === FALSE)
		{
			$sum['stopped'] = 'the lock was lost (another run took over); nothing more was done';
			break;
		}
		$e0 = $rows[0];
		$type = dh_dreg_course_type($e0['CourseTypeId']);
		$cid = dh_dreg_logged('dh_course', $ck);
		$why = '';
		if (!$type)
		{
			$why = 'course type ' . $e0['CourseTypeId'] . ' is not in the type map';
			$sum['unknown_types'][$e0['CourseTypeId']] = TRUE;
		}
		elseif ($cid && !db_query('select 1 from dh_course where c_id = :c and ifnull(c_deleted, 0) = 0', array(':c' => $cid))->fetchField())
			$why = "imported before as course $cid, which is now deleted or gone";
		elseif (!$cid && ($clash = dh_dreg_clash($opts['centre'], $type['td_id'], $e0['start'], $e0['end'])))
			$why = "DIPI already has course $clash of this type starting or ending on the same day";
		if ($why !== '')
		{
			$sum['courses_refused']++;
			$sum['refused'][] = "$ck: $why (" . count($rows) . ' rows)';
			$say("  REFUSED $ck: $why");
			continue;
		}
		$sum[$cid ? 'courses_reused' : 'courses_new']++;
		$new = array();
		$c = array_fill_keys(array('attended', 'left', 'reviews', 'old_rows', 'aadhar', 'passport', 'city_name', 'city_pin', 'city_text'), 0);
		foreach ($rows as $e)
		{
			$key = dh_dreg_app_key($e);
			if ($cid && dh_dreg_logged('dh_applicant', $key))
			{
				$sum['applications_done']++;
				continue;
			}
			$p = $people[$e['StudentId']];
			$x = dh_dreg_applicant($e, $p, (int) $cid, $opts['centre'], $opts['uid']);
			if ($latest[$e['StudentId']] === $key)
			{
				$x['ac'] = dh_dreg_old_student($p, $opts['uid']);
				$c['old_rows']++;
				if ($p['Comments'] !== '' && !dh_dreg_logged('dh_applicant_reviews', $p['StudentId']))
				{
					$x['review'] = dh_dreg_review_html($p['Comments']);
					$c['reviews']++;
				}
			}
			$c[$x['a']['a_attended'] ? 'attended' : 'left']++;
			$c['city_' . $x['city']]++;
			if ($x['a']['a_aadhar'] !== '')
				$c['aadhar']++;
			if ($x['a']['a_passport'] !== '')
				$c['passport']++;
			$new[$key] = $x;
		}
		$line = sprintf('  %d/%d %s: %d new applications (%d attended, %d left)', $n, $sum['courses'], $ck, count($new), $c['attended'], $c['left']);
		if (!$opts['apply'])
		{
			// Dry run: would each person (at their latest attended row, outside 1-Day courses) be linked to an existing student?
			if ($type['td_key'] !== '1-DayOSC')
				foreach ($new as $key => $x)
					if ($x['a']['a_attended'] && $latest[$x['a']['a_source_id']] === $key)
					{
						$m = dh_student_find($x['a']);
						$sum[$m['sid'] ? 'people_linked' : 'people_new']++;
					}
		}
		else
		{
			$txn = db_transaction();
			try
			{
				if (!$cid)
					$cid = dh_dreg_insert_course($opts['centre'], $type, $e0, $opts['batch'], $opts['uid']);
				foreach ($new as $key => $x)
				{
					$x['a']['a_course'] = $cid;
					dh_dreg_insert_application($x, $key, $opts['batch'], $opts['uid']);
				}
			}
			catch (Throwable $t)
			{
				$txn->rollback();
				unset($txn);
				$sum['stopped'] = dh_dreg_stop($opts, $ck, 'saving the course and its applications', $t);
				break;
			}
			unset($txn);                                           // commit
			$line .= " -> course $cid";
		}
		foreach ($c as $k => $v)
			$sum[$k] += $v;
		$sum['applications_new'] += count($new);
		if ($opts['apply'] && ($new || !dh_dreg_course_synced($cid)))
		{
			try
			{
				$s = dh_dreg_sync_course($cid, $opts['batch'], $opts['uid'], $opts['mail_fn']);
			}
			catch (Throwable $t)
			{
				$say($line);
				$sum['stopped'] = dh_dreg_stop($opts, $ck, "the student records of course $cid", $t);
				break;
			}
			$sum['courses_synced']++;
			$sum['students'] += $s['students'];
			$sum['students_new'] += $s['students_new'];
			$line .= sprintf(', student records: %d students, %d new', $s['students'], $s['students_new']);
			if ($s['errors'] || $s['mail_failed'] || $s['emails'])
			{
				$say($line);
				$sum['stopped'] = "$ck: the student records of course $cid had {$s['errors']} errors and {$s['mail_failed']} letter tries "
					. "(see the 'Finalization Error' log); fix the cause, then run again with --apply --resume={$opts['batch']}";
				break;
			}
		}
		$say($line);
	}
	return $sum;
}

/* ---------- Undo ---------- */

/* Undo one import batch. Dry run (default): counts only. Apply: first the student records (dh_backfill_undo:
   removes the students the batch made and puts back the boxes it filled), then the batch's applications with all
   their rows, then its courses that are left empty. Kept, so no staff work is lost: an application changed since
   (a_updated set, a_updated_by not the import's user, or a review by another user) with all its rows, and a course
   that still has applications, teachers or student course records. */
function dh_dreg_undo($batch, $apply, $uid)
{
	$r = array('log_rows' => db_query('select il_table, count(*) from dh_import_log where il_batch = :b group by il_table', array(':b' => $batch))->fetchAllKeyed());
	$changed = '(a_updated is not null or a_updated_by <> :u1 or exists (select 1 from dh_applicant_reviews where ar_applicant = a_id and ar_user <> :u2))';
	if (!$apply)
	{
		$r['students'] = dh_backfill_undo($batch, FALSE);
		$r['applications_kept'] = (int) db_query("select count(*) from dh_import_log join dh_applicant on a_id = il_row where il_batch = :b
			and il_table = 'dh_applicant' and $changed", array(':b' => $batch, ':u1' => $uid, ':u2' => $uid))->fetchField();
		return $r;
	}
	$r['students'] = dh_backfill_undo($batch, TRUE);
	$r += array('applications_deleted' => 0, 'applications_kept' => 0, 'courses_deleted' => 0, 'courses_kept' => 0);
	$last = 0;
	do
	{
		$chunk = db_query("select il_id, il_row, il_key from dh_import_log where il_batch = :b and il_table = 'dh_applicant' and il_id > :last order by il_id limit 500",
			array(':b' => $batch, ':last' => $last))->fetchAll();
		if (!$chunk)
			break;
		$last = end($chunk)->il_id;
		$ids = array();
		foreach ($chunk as $l)
			$ids[(int) $l->il_row] = $l->il_key;
		$kept = db_query("select a_id from dh_applicant where a_id in (:ids) and $changed", array(':ids' => array_keys($ids), ':u1' => $uid, ':u2' => $uid))->fetchCol();
		foreach ($kept as $k)
			unset($ids[(int) $k]);
		$r['applications_kept'] += count($kept);
		if (!$ids)
			continue;
		$a = array_keys($ids);
		$txn = db_transaction();
		try
		{
			$rev = db_query('select ar_id from dh_applicant_reviews where ar_applicant in (:a)', array(':a' => $a))->fetchCol();
			if ($rev)
			{
				db_delete('dh_applicant_reviews')->condition('ar_id', $rev, 'IN')->execute();
				db_delete('dh_import_log')->condition('il_batch', $batch)->condition('il_table', 'dh_applicant_reviews')->condition('il_row', $rev, 'IN')->execute();
			}
			db_delete('dh_applicant_course')->condition('ac_applicant', $a, 'IN')->execute();
			db_delete('dh_applicant_extra')->condition('ae_applicant', $a, 'IN')->execute();
			db_delete('dh_applicant_attended')->condition('aa_applicant', $a, 'IN')->execute();
			db_delete('dh_log')->condition('l_module', 'Applicant')->condition('l_identifier', $a, 'IN')->condition('l_user', (int) $uid)->execute();
			db_delete('dh_applicant')->condition('a_id', $a, 'IN')->execute();
			db_delete('dh_import_log')->condition('il_batch', $batch)
				->condition('il_table', array('dh_applicant', 'dh_applicant_attended', 'dh_applicant_extra', 'dh_applicant_course'), 'IN')
				->condition('il_key', array_values($ids), 'IN')->execute();
		}
		catch (Throwable $t)
		{
			$txn->rollback();
			throw $t;
		}
		unset($txn);
		$r['applications_deleted'] += count($a);
	}
	while (count($chunk) == 500);
	foreach (db_query("select il_id, il_row from dh_import_log where il_batch = :b and il_table = 'dh_course'", array(':b' => $batch))->fetchAll() as $l)
	{
		$cid = (int) $l->il_row;
		if (db_query('select 1 from dh_applicant where a_course = :c limit 1', array(':c' => $cid))->fetchField()
			|| db_query('select 1 from dh_course_teacher where ct_course = :c limit 1', array(':c' => $cid))->fetchField()
			|| db_query('select 1 from dh_student_course where sc_course = :c limit 1', array(':c' => $cid))->fetchField())
		{
			$r['courses_kept']++;
			continue;
		}
		$txn = db_transaction();
		try
		{
			db_delete('dh_course_stat')->condition('cs_course', $cid)->execute();
			db_delete('dh_course_log')->condition('crl_course', $cid)->execute();
			db_delete('dh_course')->condition('c_id', $cid)->execute();
			db_delete('dh_import_log')->condition('il_id', $l->il_id)->execute();
		}
		catch (Throwable $t)
		{
			$txn->rollback();
			throw $t;
		}
		unset($txn);
		$r['courses_deleted']++;
	}
	return $r;
}
