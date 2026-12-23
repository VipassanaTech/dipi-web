<?php
// Activity Log of an application (owner, 23 Dec 2026). The log message and the user name were printed as HTML, so a
// script typed into a transfer comment ran in the browser of every staff member who opened the Activity Log, and
// addresses written as "Name <address>" were hidden by the browser. Now both are shown as text, and the application id
// is passed to the database separately. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-activity-log-escape.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  $centre = t_make_centre();
  $course = t_make_course(array('c_center' => $centre, 'c_name' => 'Zzqtest Activity Log'));
  $app = t_make_applicant($course, array('a_center' => $centre));
  $other = t_make_applicant($course, array('a_center' => $centre));
  $uid = (int) db_query("select max(uid) from users")->fetchField() + 1;
  db_insert('users')->fields(array('uid' => $uid, 'name' => 'zzq<b>user</b>' . $uid, 'pass' => '', 'mail' => '', 'status' => 1,
    'created' => REQUEST_TIME, 'init' => '', 'data' => serialize(array())))->execute();
  $log = function ($a, $event, $msg) use ($centre, $uid) {
    db_insert('dh_log')->fields(array('l_center' => $centre, 'l_module' => 'Applicant', 'l_identifier' => $a,
      'l_event' => $event, 'l_msg' => $msg, 'l_tstamp' => '2026-12-10 10:00:00', 'l_user' => $uid))->execute();
  };
  $cells = function ($html) { return substr_count($html, 'class="lg-when"'); };
  $before = $cells(dh_app_activity_html($app));   // a new application already has its "New Status" line
  $log($app, 'Status Change', 'zzq moved: <script>alert(1)</script>');
  $log($app, 'Letter', 'zzq letter sent to Zzq Name <zzq@example.invalid>');
  $log($app, 'LC Workflow', 'zzq lc step');
  $log($app, 'Room', 'zzq room event (not on this page)');
  $log($other, 'Letter', 'zzq other application');

  $out = dh_app_activity_html($app);
  t_ok(strpos($out, '<h4>Activity Log</h4>') !== FALSE, 'page heading is there');
  t_ok(strpos($out, '<script>alert(1)') === FALSE && strpos($out, '&lt;script&gt;alert(1)') !== FALSE, 'a script in a message is shown as text');
  t_ok(strpos($out, 'Zzq Name &lt;zzq@example.invalid&gt;') !== FALSE, 'an address in <...> is now visible');
  t_ok(strpos($out, '<b>user</b>') === FALSE && strpos($out, 'zzq&lt;b&gt;user&lt;/b&gt;') !== FALSE, 'user name is shown as text');
  t_ok(strpos($out, 'zzq lc step') !== FALSE, 'LC Workflow lines are listed');
  t_ok(strpos($out, 'zzq room event') === FALSE, 'other events are left out (as before)');
  t_ok(strpos($out, 'zzq other application') === FALSE, "another application's lines are left out");
  t_ok(strpos(dh_app_activity_html("$app' or '1'='1"), 'zzq other application') === FALSE, 'a quote in the id cannot widen the list');
  t_eq($cells($out) - $before, 3, 'exactly the 3 new lines are added (Room and the other application are not)');
});

t_done();
