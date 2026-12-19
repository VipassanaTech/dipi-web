<?php
// The app log (owner, 19 Dec 2026). Every application from the app is written to /var/log/vri-app.log, kept for a
// while for support. The photo was most of that file (about 7 GB for 60 days), and saved applications keep their
// photo in S3, so the photo is no longer written there; everything else is written as before. (The file itself is
// made readable by admins only on the server, outside this code.)
// The log path can be pointed elsewhere with the variable vri_app_log_file, so this test writes to a scratch file.
// The application used is refused before anything is saved; nothing is sent. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-api-app-log.php
require __DIR__ . '/lib.php';

$photo = str_repeat('QUJD', 3000);   // made-up "photo", 12000 characters
$q = function ($v) { return array('data' => http_build_query($v)); };

echo "The photo is left out, the rest is kept\n";
$out = _api_app_log_data($q(array('type' => 'Student', 'fname' => 'Zzqtest', 'photo_name' => 'p.jpg', 'photo_data' => $photo, 'lname' => 'Logperson')));
t_ok(strpos($out, 'QUJDQUJD') === FALSE, 'photo data not in the log');
t_ok(strpos($out, 'photo_data=[photo, 12000 characters, not logged]') !== FALSE, 'the log says a photo of that size was sent');
t_ok(strpos($out, 'fname=Zzqtest') !== FALSE && strpos($out, 'lname=Logperson') !== FALSE && strpos($out, 'photo_name=p.jpg') !== FALSE, 'the other fields are kept');
$out = _api_app_log_data($q(array('photo_data' => $photo, 'fname' => 'Zzqfirst')));
t_ok(strpos($out, 'QUJD') === FALSE && strpos($out, 'fname=Zzqfirst') !== FALSE, 'photo as the first field');
$out = _api_app_log_data($q(array('fname' => 'Zzqlast', 'photo_data' => $photo)));
t_ok(strpos($out, 'QUJD') === FALSE && strpos($out, 'fname=Zzqlast') !== FALSE, 'photo as the last field');
$plain = $q(array('fname' => 'Zzqnophoto', 'photo_data' => ''));
t_eq(_api_app_log_data($plain), print_r($plain, TRUE), 'no photo: written exactly as before');

echo "\nA real call writes one line to the log, without the photo\n";
global $conf;
$file = tempnam(sys_get_temp_dir(), 'zzq-app-log-');
$conf['vri_app_log_file'] = $file;
t_in_txn(function () use ($q, $photo, $file) {
  $centre = t_make_centre();
  $course = t_make_course(array('c_center' => $centre, 'c_combined_seat_course' => 0));
  $res = _api_post_application($centre, $course, $q(array('type' => 'Nobody', 'fname' => 'Zzqtest', 'photo_name' => 'p.jpg', 'photo_data' => $photo)));
  t_eq($res['Result'], 'Error', 'the made-up application is refused before saving');
  $log = file_get_contents($file);
  t_eq(substr_count($log, "Centre: $centre, Course: $course, D: "), 1, 'one log entry for that centre and course');
  t_ok(strpos($log, 'fname=Zzqtest') !== FALSE, 'the typed fields are in the log');
  t_ok(strpos($log, 'QUJD') === FALSE, 'the photo is not');
});
unset($conf['vri_app_log_file']);
@unlink($file);

t_done();
