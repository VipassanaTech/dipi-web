<?php
// Saving the application form (Add / Edit): the city lookup (owner, 30 Nov 2026). The form holds the city NAME; the save
// finds its number by country + state + name, else by the PIN code, else adds the city. All four are plain text boxes and
// are given to the query as values: an apostrophe in the city made the whole save fail (7 times since 2 Oct).
// The REAL save (dh_ma_applicant_form_submit) runs and is stopped right after the applicant row is written (a made-up
// column makes the next table's write fail), so no PDF, letter or redirect. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-app-city-save.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  $centre = t_make_centre();
  $course = t_make_course(array('c_center' => $centre, 'c_combined_seat_course' => 0));
  $city = function ($name, $state = 'Q1') { return (int) db_insert('dh_city')->fields(array('c_country' => 'ZZ', 'c_state' => $state, 'c_name' => $name))->execute(); };
  $named = function ($name) { return (int) db_query("select count(*) from dh_city where c_country = 'ZZ' and c_name = :n", array(':n' => $name))->fetchField(); };
  $plain = $city('Zzqplain');
  $apos = $city("Zz'qian");
  $pin_city = $city('Zzqpin');
  $hidden = $city('Zzqhidden');
  db_insert('dh_pin_code')->fields(array('pc_city' => $pin_city, 'pc_pin' => 'ZZQ0001', 'pc_place' => 'Zzq', 'pc_state_str' => '', 'pc_city_str' => ''))->execute();

  // The saved city number after a save, or the text of the error that stopped the save before the applicant row was written.
  $save = function ($in, $add = FALSE) use ($centre, $course) {
    static $n = 0; $n++;
    $app = $add ? 0 : t_make_applicant($course, array('a_attended' => 0, 'a_status' => 'Received', 'a_city' => 7));
    $first = "Zzqcity$n";
    $_GET['q'] = $add ? "app/add/$centre/$course" : "app/$app/edit";
    drupal_static_reset('arg');
    $input = $in + array('a_f_name' => $first, 'a_l_name' => 'Person', 'a_gender' => 'M', 'a_type' => 'Student', 'a_old' => 0, 'a_source' => 'Online', 'a_country' => 'ZZ',
      'a_state' => 'Q1', 'a_city' => '', 'a_zip' => '', 'a_friend_family_details' => '', 'attending' => 0, 'ae_zzq_no_such_column' => 'stop here')
      + array_fill_keys(array('ae_desc_medication', 'ae_desc_physical', 'ae_desc_mental', 'ae_desc_addiction_past', 'ae_desc_addiction_current', 'ae_desc_other_technique',
        'ae_ch_course_detail', 'ae_ch_practice_detail', 'ae_pregnant_detail'), '')
      + ($add ? array('a_dob' => '1980-01-01', 'a_email' => '', 'a_phone_mobile' => '', 'a_photo' => '', 'a_uri' => '', 'a_aadhar' => '', 'a_pancard' => '', 'a_voter_id' => '', 'a_passport' => '') : array());
    $fs = array('input' => $input, 'values' => $input);
    $GLOBALS['dh_letter_capture'] = array();   // letters recorded, never sent
    $err = '';
    try { dh_ma_applicant_form_submit(array(), $fs); } catch (Exception $e) { $err = $e->getMessage(); }
    unset($GLOBALS['dh_letter_capture']);
    if (strpos($err, 'ae_zzq_no_such_column') === FALSE)
      return 'stopped early: ' . substr($err, 0, 60);
    return (int) db_query("select a_city from dh_applicant where a_f_name = :f and a_center = :c", array(':f' => $first, ':c' => $centre))->fetchField();
  };

  echo "Same as before\n";
  t_eq($save(array('a_city' => 'Zzqplain')), $plain, 'C1 an ordinary city: its number');
  t_eq($save(array('a_city' => 'Zzqplain', 'a_zip' => 'ZZQ0001')), $plain, 'C2 ... the name decides, not the PIN code');
  t_eq($save(array('a_city' => 'Zzqnowhere', 'a_zip' => 'ZZQ0001')), $pin_city, 'C3 an unknown city with a known PIN code: the city of that PIN code');
  $id = $save(array('a_city' => 'Zzqnew'));
  t_ok($id > $hidden && $named('Zzqnew') == 1, 'C4 an unknown city without a known PIN code: added');
  t_eq(array($save(array('a_city' => 'Zzqnew')), $named('Zzqnew')), array($id, 1), 'C5 ... and found the next time, not added again');
  t_eq($save(array('a_city' => '')), 7, 'C6 an empty city: the saved one stays');

  echo "An apostrophe in the city\n";
  t_eq(array($save(array('a_city' => "Zz'qian")), $named("Zz'qian")), array($apos, 1), 'C7 Edit: the city is found, nothing added');
  t_eq(array($save(array('a_city' => "Zz'qian"), TRUE), $named("Zz'qian")), array($apos, 1), 'C8 Add: the same');
  t_eq($save(array('a_city' => "Zz'nowhere", 'a_zip' => 'ZZQ0001')), $pin_city, 'C9 unknown, known PIN code: the city of that PIN code');
  $id = $save(array('a_city' => "Zz'new"));
  t_ok(is_int($id) && $id > $hidden && $named("Zz'new") == 1, 'C10 unknown: added with its apostrophe, as typed');
  t_eq(array($save(array('a_city' => "Zz'new")), $named("Zz'new")), array($id, 1), 'C11 ... and found the next time');
  $id = $save(array('a_city' => 'Zzqslash\\'));
  t_ok(is_int($id) && $id > $hidden && $named('Zzqslash\\') == 1, 'C12 a backslash at the end: saved too');

  echo "Database commands in the boxes are plain text\n";
  $bad = function ($in) use ($save) { return $save($in + array('a_city' => 'Zzqnone')); };
  foreach (array(
    'C13 city' => array('a_city' => "zz' union select $hidden -- "),
    'C14 country' => array('a_country' => "'or 1#"),
    'C15 state' => array('a_state' => "'or 1#"),
    'C16 PIN code' => array('a_zip' => "'or ci.c_id=$pin_city#"),
  ) as $label => $in) {
    $max = (int) db_query("select max(c_id) from dh_city")->fetchField();
    $id = $bad($in);
    t_ok(is_int($id) && $id > $max, "$label: no existing city is picked (the unknown city is added)" . (is_int($id) && $id > $max ? '' : ' (got ' . var_export($id, TRUE) . ", max was $max)"));
  }
});
t_done();
