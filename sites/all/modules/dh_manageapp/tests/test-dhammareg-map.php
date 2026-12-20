<?php
require __DIR__ . '/lib.php';
require __DIR__ . '/dhammareg-fixture.inc';
echo "DhammaReg import: mapping values\n";
$want = array('10day' => '10-Day', '3DayOld' => '3-DayOSC', 'Sati' => 'Satipatthana', 'Work' => 'ServicePeriod', '7dayTeen' => '7-DayTeen', 'Teen' => '7-DayTeen',
  '20day' => '20-DayOSC', '30day' => '30-DayOSC', '45day' => '45-DayOSC', 'SPC10' => '10-DaySpecial', 'ChildCours' => 'Child-Teen', 'ChildTeen' => 'Child-Teen',
  '2DayOld' => '2-DayOSC', 'DaySit' => '1-DayOSC', 'OSProgram' => 'Other');
foreach ($want as $code => $key) {
  $t = dh_dreg_course_type($code);
  $id = db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = :k order by td_id limit 1", array(':k' => $key))->fetchField();
  t_ok($t && $t['td_key'] === $key && (string) $t['td_id'] === (string) $id, "$code is $key");
}
$sati = dh_dreg_course_type('Sati');
t_eq($sati['td_id'], 41, 'Sati is the 8-day STP Course (41), not STP-9 (76): all 62 DhammaReg Sati courses are 8 days');
$os = dh_dreg_course_type('OSProgram');
$ten = dh_dreg_course_type('10day');
t_eq($os['description'], 'OSProgram', 'Other is titled with the DhammaReg name');
t_eq($ten['description'], NULL, 'a mapped type gets no description');
t_eq(dh_dreg_course_type('Zzqnew'), NULL, 'a code not in the map is refused');

t_eq(dh_dreg_country('in'), array('code' => 'IN', 'isd' => 91, 'nationality' => 'Indian'), 'India');
t_eq(dh_dreg_country('ZZ'), array('code' => '', 'isd' => 0, 'nationality' => ''), 'an unknown country');
t_eq(dh_dreg_state('IN', 'rj'), 'RJ', 'a state DIPI has for that country');
t_eq(dh_dreg_state('IN', 'ZQ'), '', 'a state DIPI does not have');
t_eq(dh_dreg_state('', 'RJ'), '', 'no country, no state');

$cities = db_query('select count(*) from dh_city')->fetchField();
$c = db_query("select min(c_id) id, c_state s, c_name n from dh_city where c_country = 'IN' and c_state <> '' and c_name regexp '^[A-Za-z ]+$' group by c_state, c_name having count(*) = 1 limit 1")->fetchAssoc();
t_eq(dh_dreg_city('IN', $c['s'], ' ' . strtoupper($c['n']) . ' ', ''), array('id' => (int) $c['id'], 'how' => 'name'), 'a city found by name (any case, spaces trimmed)');
// (no {n} in SQL: Drupal reads {...} as a table name)
$pin = db_query("select pc_pin p, min(pc_city) c from dh_pin_code where pc_city > 0 and char_length(pc_pin) = 6 and pc_pin regexp '^[1-9][0-9]+$' group by pc_pin having count(distinct pc_city) = 1 limit 1")->fetchAssoc();
t_eq(dh_dreg_city('IN', 'RJ', 'Zzqnowhere', $pin['p']), array('id' => (int) $pin['c'], 'how' => 'pin'), 'else by a PIN of exactly one city');
t_eq(dh_dreg_city('IN', 'RJ', 'Zzqnowhere', '000000'), array('id' => NULL, 'how' => 'text'), 'else kept as text');
t_eq(dh_dreg_city('US', '', 'Zzqnowhere', $pin['p']), array('id' => NULL, 'how' => 'text'), 'a PIN is used only in India');
t_eq(db_query('select count(*) from dh_city')->fetchField(), $cities, 'no city is ever added');

t_eq(dh_dreg_mobile('919829012345', 91), array(91, '9829012345'), '91 + 10 digits');
t_eq(dh_dreg_mobile('09829012345', 91), array(91, '9829012345'), 'a leading 0 is dropped');
t_eq(dh_dreg_mobile('98290 12345', 91), array(91, '9829012345'), 'spaces inside one number');
t_eq(dh_dreg_mobile('9829012345, 9414012345', 91), array(91, '9829012345'), 'two numbers: the first');
t_eq(dh_dreg_mobile('9829012345 9414012345', 91), array(91, '9829012345'), 'two numbers with only a space: the first');
t_eq(dh_dreg_mobile('+1 415 555 0100', 1), array(1, '4155550100'), 'a + number loses its country code');
t_eq(dh_dreg_mobile('4155550100', 1), array(1, '4155550100'), 'a 10-digit number keeps its digits');
t_eq(dh_dreg_mobile('+49 1512 3456789', 49), array(49, '15123456789'), 'Germany');
t_eq(dh_dreg_mobile('12345', 0), array(NULL, '12345'), 'no known country: no code');
t_eq(dh_dreg_mobile('', 91), array(NULL, ''), 'empty');
$long = dh_dreg_mobile('+91 98290123451234567890', 91);
t_eq(strlen($long[1]), 18, 'never more than 18 digits');

$aad = '';
for ($d = 0; $d <= 9 && $aad === ''; $d++)
  if (dh_aadhaar_valid('23456789012' . $d)) $aad = '23456789012' . $d;
t_ok($aad !== '', 'a made-up Aadhaar that passes the check');
$none = array('a_aadhar' => '', 'a_passport' => '');
t_eq(dh_dreg_ids(substr($aad, 0, 4) . ' ' . substr($aad, 4, 4) . ' ' . substr($aad, 8), 'IN'), array('a_aadhar' => $aad, 'a_passport' => ''), 'a clear Aadhaar in India');
t_eq(dh_dreg_ids(substr($aad, 0, 11) . (((int) substr($aad, 11) + 1) % 10), 'IN'), $none, 'an unclear 12-digit number is left out');
t_eq(dh_dreg_ids('K1234567', 'IN'), $none, 'a passport-shaped number in India is left out');
t_eq(dh_dreg_ids('k1234567', 'DE'), array('a_aadhar' => '', 'a_passport' => 'K1234567'), 'a passport outside India');
t_eq(dh_dreg_ids('12345678', 'DE'), $none, 'digits only: left out');
t_eq(dh_dreg_ids('ABCDEFGHJ', 'DE'), $none, 'letters only: left out');
t_eq(dh_dreg_ids('', 'IN'), $none, 'empty');

t_eq(dh_dreg_language('HI'), 'Hindi', 'HI is Hindi');
t_eq(dh_dreg_language('hi_'), 'Hindi', 'hi_ is Hindi');
t_eq(dh_dreg_language('Zz'), '', 'an unknown code');
t_eq(dh_dreg_code_ymd('2019/05/19-THA-10day-AM2'), array(2019, 5, 19), 'a course code with a day');
t_eq(dh_dreg_code_ymd('2004/11-Dhamma-Thali'), array(2004, 11, NULL), 'a course code with a month');
t_eq(dh_dreg_code_ymd('2004/13/01-X'), array(2004, NULL, NULL), 'a wrong month');
t_eq(dh_dreg_code_ymd('2019/02/30-X'), array(2019, 2, NULL), 'a wrong day');
t_eq(dh_dreg_code_ymd('junk'), array(NULL, NULL, NULL), 'no date');
t_eq(dh_dreg_status('STATUS-ATTENDED'), 'Attended', 'Attended');
t_eq(dh_dreg_status('STATUS-LEFT'), 'Left', 'Left');

$P = function ($id, $over = array()) { return array_combine(dreg_student_head(), dreg_student($id, $over)); };
$E = function ($id, $status = 'Completed', $over = array()) {
  $e = array_combine(dreg_enroll_head(), dreg_enroll($id, '10day', '2019-05-09', '2019-05-20', $status, $over));
  return $e + array('start' => '2019-05-09', 'end' => '2019-05-20');
};
$p = $P('ZZQ101', array('LastName' => '.', 'Birthdate' => dreg_date('1890-01-01'), 'Gender' => '', 'CellPhone' => '919829012345', 'HomePhone' => str_repeat('1', 25),
  'Address2' => 'Near Temple', 'ParentName' => 'Zzqparent', 'MonkNunFlag' => '1', 'NativeCountryCode' => 'DE', 'Occupation' => 'Farmer', 'OtherIDNumber' => $aad, 'City' => 'Zzqnowhere'));
$x = dh_dreg_applicant($E('ZZQ101', 'Left early', array('Sitting' => '0', 'Gender' => 'F', 'PartTime' => '1', 'WillingToServe' => '1', 'LeftEarlyReason' => 'health')), $p, 777, 888, 15);
$a = $x['a'];
t_eq(array($a['a_course'], $a['a_center'], $a['a_type'], $a['a_status'], $a['a_attended'], $a['a_old']), array(777, 888, 'Sevak', 'Left', 0, 1), 'a server who left: Sevak, Left, not attended, old student');
t_eq(array($a['a_l_name'], $a['a_dob'], $a['a_gender']), array('', NULL, 'F'), 'last name "." is empty; a birth date before 1900 is none; gender from the enrollment');
t_ok(array_key_exists('a_m_name', $a) && $a['a_m_name'] === '', 'middle name is an empty text, not missing (a missing one blanks the whole name on the lists)');
t_eq(array($a['a_mob_country'], $a['a_phone_mobile'], strlen($a['a_phone_home'])), array(91, '9829012345', 20), 'mobile split; home phone cut to 20');
t_eq($a['a_address'], '1 Test Road, Near Temple', 'the two address lines joined');
t_eq(array($a['a_city'], $a['a_city_str'], $a['a_state'], $a['a_country'], $x['city']), array(NULL, 'Zzqnowhere', 'RJ', 'IN', 'text'), 'an unknown city is kept as text');
t_eq(array($a['a_monk'], $a['a_willing_to_serve'], $a['a_lang_1'], $a['a_occupation']), array(1, 1, 'Hindi', 'Farmer'), 'monk, willing to serve, language, occupation');
t_eq(array($a['a_emergency_name'], $a['a_emergency_relation']), array('Zzqparent', 'Parent'), 'the parent as the emergency contact');
t_eq(array($a['a_aadhar'], $a['a_passport'], $a['a_pancard'], $a['a_voter_id']), array($aad, '', '', ''), 'the Aadhaar');
t_eq(array($a['a_attended_mail'], $a['a_created'], $a['a_created_by'], $a['a_updated_by']), array('2019-05-20 00:00:00', '2019-05-09 00:00:00', 15, 15), 'dated as mailed at the course end; created at the start, by the given user');
t_eq(array($a['a_source'], $a['a_source_id'], $a['a_internal_note']), array('DhammaReg', 'ZZQ101', 'Part-time (DhammaReg)'), 'the DhammaReg mark, the old ID, the part-time note');
t_eq(array($x['aa']['aa_left'], $x['aa']['aa_left_comment'], $x['aa']['aa_left_on'], $x['aa']['aa_group']), array(1, 'Left early (DhammaReg): health', NULL, 1), 'the left comment with the reason');
t_eq($x['ae']['ae_nationality'], 'German', 'nationality from the native country');
$y = dh_dreg_applicant($E('ZZQ102'), $P('ZZQ102'), 1, 2, 15);
t_eq(array($y['a']['a_type'], $y['a']['a_status'], $y['a']['a_attended'], $y['a']['a_old'], $y['a']['a_gender']), array('Student', 'Attended', 1, 0, 'M'), 'a new student who completed');
t_eq(array($y['aa']['aa_left'], $y['aa']['aa_left_comment'], $y['a']['a_internal_note'], $y['a']['a_emergency_relation']), array(0, NULL, '', ''), 'no left comment, no note, no parent');
$z = dh_dreg_applicant($E('ZZQ103', 'Completed', array('OldStudent' => '1')), $P('ZZQ103'), 1, 2, 15);
t_eq($z['a']['a_old'], 1, 'an old student');

$o = dh_dreg_old_student($P('ZZQ104', array('NumberSat' => '12', 'NumberServed' => '3', 'NumberSatChildTeen' => '2', 'NumberServedChildTeen' => '1',
  'SatipatthanaFlag' => '1', 'LongCourseFlag' => '0', 'FirstCourse' => '2004/11-Dhamma-Thali', 'LastCourse' => '2019/05/19-THA-10day-AM2')), 15);
t_eq(array($o['ac_10d'], $o['ac_service'], $o['ac_teen'], $o['ac_stp'], $o['ac_20d']), array(12, 3, 2, 1, 0), 'the counts');
t_eq(array($o['ac_first_year'], $o['ac_first_month'], $o['ac_first_day'], $o['ac_first_location_str']), array(2004, 11, NULL, '2004/11-Dhamma-Thali'), 'the first course');
t_eq(array($o['ac_last_year'], $o['ac_last_month'], $o['ac_last_day'], $o['ac_last_location_str']), array(2019, 5, 19, '2019/05/19-THA-10day-AM2'), 'the last course');
t_eq($o['ac_comment'], 'DhammaReg totals: sat 12, served 3, children/teen sat 2, served 1; Satipatthana yes; long course no', 'the raw totals in the comment');
$o2 = dh_dreg_old_student($P('ZZQ105', array('NumberSat' => '-4', 'NumberServed' => '123456')), 15);
t_eq(array($o2['ac_10d'], $o2['ac_service']), array(0, 9999), 'a negative count is 0, a huge one is capped at 9999');
t_eq(dh_dreg_review_html("Has <b>asthma</b> & knee pain\nNeeds chair"),
  "<p><strong>From DhammaReg (old system):</strong><br>Has &lt;b&gt;asthma&lt;/b&gt; &amp; knee pain<br>\nNeeds chair</p>", 'a staff comment made safe, line break kept');
t_done();
