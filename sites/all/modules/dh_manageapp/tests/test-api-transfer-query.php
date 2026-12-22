<?php
// WhatsApp/SMS TRANSFER (owner, 22 Dec 2026). "TRANSFER <centre> <date> [AppID]" moves the sender's upcoming
// application to the same kind of course at another centre. The centre and date words were pasted into the query,
// so a quote mark changed the query itself: a made-up centre name could reach a course at any centre, and typed
// database commands ran inside DIPI. Now every value is given to the query separately, the date must look like a
// date (2027-02-17, 2027-2-7 and 2027/02/17 all moved real applications, so all are kept) and the AppID must be a number.
// The TRANSFER message is only run on paths that change nothing (every target course is Full): no application is
// moved by it and nothing is sent. The move itself is tested on its own. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-api-transfer-query.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  // Far-future dates, so no real course can ever be reached by these messages.
  $from_day = '2099-02-14'; $day = '2099-03-14';
  if ((int) db_query("select count(*) from dh_course where c_start between '2099-01-01' and '2099-12-31'")->fetchField() > 0) {
    t_ok(FALSE, 'a real course exists in 2099: refusing to run'); return;
  }
  $type = (int) db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '10-Day'")->fetchField();
  $centre = function ($code) {
    $id = t_make_centre();
    db_update('dh_center')->fields(array('c_subdomain' => $code))->condition('c_id', $id)->execute();
    return $id;
  };
  $course = function ($centre_id, $start, $status, $name) use ($type) {
    return t_make_course(array('c_center' => $centre_id, 'c_course_type' => $type, 'c_start' => $start,
      'c_end' => date('Y-m-d', strtotime($start . ' +10 days')), 'c_status' => $status, 'c_name' => $name));
  };
  $from = $centre('zzqfrom'); $to = $centre('zzqto'); $other = $centre('zzqother');
  $from_course = $course($from, $from_day, 'Open', 'Zzqtest From 10-Day');
  $to_course = $course($to, $day, 'Course Full', 'Zzqtest To 10-Day');
  $course($other, $day, 'Course Full', 'Zzqtest Other 10-Day');
  $phone = '9990000000001';
  $app = t_make_applicant($from_course, array('a_mob_country' => '999', 'a_phone_mobile' => '0000000001', 'a_attended' => 0));
  $send = function ($centre_word, $date_word, $id = '') use ($phone) { return _api_sms_keyword_transfer($phone, $centre_word, $date_word, $id); };
  // The course name is made by the database (centre / type / dates), so read it back.
  $name = function ($c) { return db_query("select c_name from dh_course where c_id = :c", array(':c' => $c))->fetchField(); };
  $full_to = 'Unable to transfer to ' . $name($to_course) . ' as either course status is FULL/Closed';
  $format = "TRANSFER <centre> <YYYY-mm-dd>\nPlease send in above format";
  $where = function () use ($app) { return db_query("select a_course from dh_applicant where a_id = :a", array(':a' => $app))->fetchField(); };

  echo "A quote mark in the centre or date word does not change the query\n";
  $r = $send("zzqnone'or'1'='1", $day);
  t_ok(strpos($r, 'No course found for centre') === 0, 'a made-up centre name finds no course at any centre (got ' . var_export($r, TRUE) . ')');
  t_eq($send('zzqto', "$day'and'1'='1"), $format, 'a date word with extra text is refused');
  t_eq($send('zzqto', $day, "1'or'1'='1"), 'AppID must be numeric', 'an AppID with extra text is refused');

  echo "\nReal messages still find the right course\n";
  t_eq($send('zzqto', $day), $full_to, 'YYYY-MM-DD');
  t_eq($send('zzqto', '2099-3-14'), $full_to, 'one-digit month');
  t_eq($send('zzqto', '2099/03/14'), $full_to, 'slashes');
  t_eq($send('ZZQTO', $day), $full_to, 'centre in capitals');
  t_eq($send('zzqto', $day, (string) $app), $full_to, 'with the AppID');
  t_eq($send('zzqto', $day, '999999999'), 'No applications found for this phone number', 'someone else\'s AppID finds nothing');
  t_ok(strpos($send('zzqnone', $day), 'No course found for centre zzqnone for date 2099-03-14') === 0, 'an unknown centre');

  echo "\nA date that is not a date gets the format help\n";
  t_eq($send('zzqto', '2099-03--14'), $format, 'double dash');
  t_eq($send('zzqto', '2099-02-30'), $format, 'no such day');
  t_eq($send('zzqto', '14-03-2099'), $format, 'day first');
  t_eq($where(), (string) $from_course, 'the application never moved');

  echo "\nMore than one application: the list, with the date written as YYYY-MM-DD\n";
  $course2 = $course($from, '2099-02-21', 'Open', 'Zzqtest From Second 10-Day');
  foreach (array($from_course, $course2) as $c)
    t_make_applicant($c, array('a_mob_country' => '999', 'a_phone_mobile' => '0000000002', 'a_attended' => 0));
  $r = _api_sms_keyword_transfer('9990000000002', 'zzqto', '2099-3-14', '');
  t_ok(strpos($r, 'Multiple applications found for this phone number') === 0, 'the list is sent');
  t_ok(substr($r, -strlen("Send TRANSFER zzqto 2099-03-14 AppID")) === "Send TRANSFER zzqto 2099-03-14 AppID", 'asks for the AppID with a clean date');
  t_eq(_api_sms_keyword_transfer('9990000000009', 'zzqto', $day, ''), 'No applications found for this phone number', 'a phone with no applications');

  echo "\nThe move itself\n";
  $open = $course($to, '2099-04-11', 'Open', 'Zzqtest To Open 10-Day');
  $row = db_query("select a_id, a_status, a_course, c_name from dh_applicant join dh_course on a_course = c_id where a_id = :a", array(':a' => $app))->fetchAssoc();
  $target = db_query("select c_id, c_center, c_name from dh_course where c_id = :c", array(':c' => $open))->fetchAssoc();
  _api_transfer_move($row, $target);
  $moved = db_query("select a_center, a_course, a_transferred_course from dh_applicant where a_id = :a", array(':a' => $app))->fetchAssoc();
  t_eq($moved, array('a_center' => $to, 'a_course' => $open, 'a_transferred_course' => $from_course), 'new centre and course, old course kept');
  t_eq(db_query("select l_msg from dh_log where l_identifier = :a and l_event = 'Status Change' order by l_id desc limit 1", array(':a' => $app))->fetchField(),
    'Re-Applied from ' . $name($from_course) . ' (Confirmed) ', 'logged as before');
});
t_done();
