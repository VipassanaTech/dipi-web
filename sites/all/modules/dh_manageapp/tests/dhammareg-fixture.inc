<?php
// Made-up DhammaReg files for the DhammaReg import tests. Never real data: names start "Zzq", emails end "@example.invalid".
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/dhammareg-import.inc';

function dreg_student_head()
{
  return array('StudentId', 'CreateDate', 'UpdateDate', 'RecordLastUpdatedBy', 'Gender', 'Birthdate', 'FirstName', 'LastName', 'Address1', 'Address2',
    'City', 'State', 'Postal code', 'HomePhone', 'WorkPhone', 'CellPhone', 'EmailAddress', 'Mailcode', 'NativeLanguage', 'NewsLanguage', 'FirstCourse',
    'LastCourse', 'LastServed', 'NumberSat', 'NumberServed', 'Occupation', 'Comments', 'HeardFrom', 'ParentName', 'NumberSatChildTeen',
    'NumberServedChildTeen', 'CountryCode', 'NativeCountryCode', 'OtherIDNumber', 'MonkNunFlag', 'SatipatthanaFlag', 'LongCourseFlag');
}

function dreg_enroll_head()
{
  return array('LocationID', 'CourseTypeId', 'CourseStartDate', 'CourseEndDate', 'StudentId', 'Sitting', 'PartTime', 'EnrollStatus', 'ApplicStatus',
    'ArriveDay', 'ArriveTime', 'DepartDay', 'DepartTime', 'Ride', 'WillingToServe', 'Gender', 'OldStudent', 'State', 'Zip', 'Country', 'HeardFrom',
    'PossibleRefList', 'ReferralAction', 'RefListAddedBy', 'LeftEarlyReason');
}

/* A date the way DhammaReg writes it: 'May  9 2019 12:00AM' (a one-digit day gets a space before it). */
function dreg_date($ymd)
{
  $t = strtotime($ymd);
  return date('M', $t) . ' ' . str_pad(date('j', $t), 2, ' ', STR_PAD_LEFT) . ' ' . date('Y', $t) . ' 12:00AM';
}

/* One made-up person as a list in header order. $over: column name => value. */
function dreg_student($id, $over = array())
{
  $p = array_merge(array_fill_keys(dreg_student_head(), ''), array('StudentId' => $id, 'CreateDate' => dreg_date('2015-01-01'), 'Gender' => 'M',
    'Birthdate' => dreg_date('1980-03-04'), 'FirstName' => 'Zzqtest', 'LastName' => 'P' . $id, 'Address1' => '1 Test Road', 'City' => 'Zzqtown',
    'State' => 'RJ', 'EmailAddress' => strtolower($id) . '@example.invalid', 'NativeLanguage' => 'HI', 'NumberSat' => '2', 'NumberServed' => '0',
    'NumberSatChildTeen' => '0', 'NumberServedChildTeen' => '0', 'CountryCode' => 'IN', 'NativeCountryCode' => 'IN', 'MonkNunFlag' => '0',
    'SatipatthanaFlag' => '0', 'LongCourseFlag' => '0'), $over);
  return array_values($p);
}

/* One made-up enrollment row as a list in header order. */
function dreg_enroll($id, $type, $start, $end, $status = 'Completed', $over = array())
{
  $e = array_merge(array_fill_keys(dreg_enroll_head(), ''), array('LocationID' => isset($GLOBALS['dreg_location']) ? $GLOBALS['dreg_location'] : 'THA', 'CourseTypeId' => $type, 'CourseStartDate' => dreg_date($start),
    'CourseEndDate' => dreg_date($end), 'StudentId' => $id, 'Sitting' => '1', 'PartTime' => '0', 'EnrollStatus' => $status, 'WillingToServe' => '0',
    'Gender' => 'M', 'OldStudent' => '0'), $over);
  return array_values($e);
}

/* A CSV file the way DhammaReg exported it: BOM, every field quoted, CRLF line ends. Returns the path. */
function dreg_write_csv($path, $head, $rows)
{
  $q = function ($v) { return '"' . str_replace('"', '""', $v) . '"'; };
  $s = "\xEF\xBB\xBF" . implode(',', array_map($q, $head)) . "\r\n";
  foreach ($rows as $r)
    $s .= implode(',', array_map($q, $r)) . "\r\n";
  file_put_contents($path, $s);
  return $path;
}

/* The two CSV rows of a broken record like the real one: $host's Address1 holds the rest of $host (TAB-joined), then the
   $hidden people one per line, then the first 16 columns of $tailp plus a broken piece; the next row holds $tailp's other 21 columns. */
function dreg_broken_rows($host, $hidden, $tailp)
{
  $lines = array(implode("\t", array_slice($host, 8)));
  foreach ($hidden as $h)
    $lines[] = implode("\t", $h);
  $lines[] = implode("\t", array_slice($tailp, 0, 16)) . "\tZzqbroke";
  return array(array_merge(array_slice($host, 0, 8), array(implode("\n", $lines)), array_fill(0, 28, '')),
    array_merge(array_slice($tailp, 16), array_fill(0, 16, '')));
}

/* A new empty folder for one test run, removed at the end. */
function dreg_tmpdir()
{
  $d = sys_get_temp_dir() . '/dreg-test-' . getmypid() . '-' . mt_rand(1000, 9999);
  mkdir($d, 0700);
  register_shutdown_function(function () use ($d) { array_map('unlink', glob("$d/*")); @rmdir($d); });
  return $d;
}
