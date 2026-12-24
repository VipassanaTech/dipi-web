<?php
// IVR "apps-status" (_api_get_apps_status): the phone number and country code must never change the database query.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-api-apps-status.php
// Made-up course and applicants inside a rolled-back transaction.
require __DIR__ . '/lib.php';

echo "IVR apps-status\n";

function as_ids($rows) {
  $ids = array();
  foreach ((array) $rows as $r) $ids[] = (int) $r['ID'];
  sort($ids);
  return $ids;
}
// Run the lookup; a database error counts as a failure, not a crash.
function as_call($phone, $cc = NULL) {
  try {
    return $cc === NULL ? _api_get_apps_status($phone) : _api_get_apps_status($phone, $cc);
  }
  catch (Exception $e) {
    return 'ERROR: ' . get_class($e);
  }
}

t_in_txn(function () {
  $course = t_make_course(array('c_start' => date('Y-m-d', strtotime('+20 days')), 'c_end' => date('Y-m-d', strtotime('+30 days')), 'c_processed' => 0));
  $p1 = '9000' . mt_rand(100000, 999999);
  $p2 = '9001' . mt_rand(100000, 999999);
  $a91 = t_make_applicant($course, array('a_phone_mobile' => $p1, 'a_mob_country' => '91', 'a_attended' => 0));
  $a1 = t_make_applicant($course, array('a_phone_mobile' => $p1, 'a_mob_country' => '1', 'a_attended' => 0));
  $other = t_make_applicant($course, array('a_phone_mobile' => $p2, 'a_mob_country' => '91', 'a_attended' => 0));

  echo "-- normal lookups\n";
  t_eq(as_ids(as_call($p1, '91')), array($a91), "phone + 91 finds that person's application");
  t_eq(as_ids(as_call($p1, '1')), array($a1), "phone + 1 finds the other country's application");
  t_eq(as_ids(as_call($p1, '')), array($a91), "empty country code means 91");
  t_eq(as_ids(as_call($p1)), array($a91), "no country code means 91");
  t_eq(as_ids(as_call($p1, '+91')), array($a91), "a leading + is allowed");
  t_eq(as_ids(as_call($p2, '91')), array($other), "another phone finds only its own application");
  $rows = as_call($p1, '91');
  t_eq(is_array($rows) ? array_keys($rows[0]) : $rows, array('ID', 'Status', 'Name', 'ConfNo', 'StartDate', 'Center', 'CourseType', 'CentreNum'), "the answer keeps the same fields");

  echo "-- tricks in the country code\n";
  t_eq(as_ids(as_call($p1, "91' or '1'='1")), array(), "an OR trick finds nothing");
  t_eq(as_ids(as_call($p1, "91' union select 1,2,3,4,5,6,7,8 -- ")), array(), "a UNION trick finds nothing");
  t_eq(as_ids(as_call($p1, "91' and sleep(0) -- ")), array(), "a comment trick finds nothing");
  t_eq(as_ids(as_call($p1, "9 1")), array(), "a space inside the code finds nothing");

  echo "-- tricks in the phone number\n";
  // (kept within the 15 letters the IVR log keeps for the caller's number)
  t_eq(as_ids(as_call("1' or '1'='1", '91')), array(), "an OR trick in the phone finds nothing");
  t_eq(as_ids(as_call("x\\' or 1=1 -- ", '91')), array(), "a backslash trick in the phone finds nothing");
});

t_done();
