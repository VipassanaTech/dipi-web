<?php
// AT scheduling Activity Log (owner, 23 Dec 2026). Log messages hold comments typed by ATs and by centre staff, and were
// printed as HTML on two pages: the centre's AT Scheduling log (at-app-activity/%atappid) and the AT's own application
// page in the AT Portal (at-portal/show-course-application/%atappid). Now everything is shown as text, except the plain
// <b>, </b> and <br> tags the code itself writes ("<b>Confirmed</b>, Email Notification sent to ...",
// "Status updated to ...<br>Comments: ..."). Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-at-activity-log-escape.php
require __DIR__ . '/lib.php';

t_ok(function_exists('dh_at_log_msg_html'), 'message helper exists');
t_ok(function_exists('dh_at_log_rows'), 'shared row builder exists');
t_ok(function_exists('dh_at_app_activity_html'), 'AT Scheduling log page builder exists');

if (function_exists('dh_at_log_msg_html')) {
  t_eq(dh_at_log_msg_html('<b>Confirmed</b>, Email Notification sent to - Zzq <zzq@example.invalid> ( Response: 1 )'),
    '<b>Confirmed</b>, Email Notification sent to - Zzq &lt;zzq@example.invalid&gt; ( Response: 1 )',
    'code-written bold stays; an address in <...> is shown');
  t_eq(dh_at_log_msg_html('Status updated to Cancelled<br>Comments: <script>alert(1)</script>'),
    'Status updated to Cancelled<br>Comments: &lt;script&gt;alert(1)&lt;/script&gt;', 'line break stays; a typed script is text');
  t_eq(dh_at_log_msg_html('a<br />b<BR>c<br/>d'), 'a<br />b<BR>c<br/>d', 'every plain spelling of a line break stays');
  $x = dh_at_log_msg_html('Comments: <b onmouseover=alert(2)>x</b> <img src=x onerror=alert(3)> <a href="javascript:alert(4)">y</a>');
  t_ok(strpos($x, '<b onmouseover') === FALSE && strpos($x, '&lt;b onmouseover=alert(2)&gt;') !== FALSE, 'a bold tag with anything extra stays text');
  t_ok(strpos($x, '<img') === FALSE && strpos($x, '<a ') === FALSE, 'image and link tags stay text');
  t_eq(dh_at_log_msg_html("Tom & Jerry's \"note\""), 'Tom &amp; Jerry&#039;s &quot;note&quot;', 'ordinary text is escaped normally');
}

if (function_exists('dh_at_log_rows') && function_exists('dh_at_app_activity_html')) {
  t_in_txn(function () {
    $ct = (int) db_query("select coalesce(max(ct_id), 0) from dh_course_teacher")->fetchField() + 900001;
    $uid = (int) db_query("select max(uid) from users")->fetchField() + 1;
    db_insert('users')->fields(array('uid' => $uid, 'name' => 'zzq<i>at</i>' . $uid, 'pass' => '', 'mail' => '', 'status' => 1,
      'created' => REQUEST_TIME, 'init' => '', 'data' => serialize(array())))->execute();
    $log = function ($id, $msg, $ts) use ($uid) {
      db_insert('dh_log')->fields(array('l_center' => 0, 'l_module' => 'Course-Teacher', 'l_identifier' => $id,
        'l_event' => 'Change', 'l_msg' => $msg, 'l_tstamp' => $ts, 'l_user' => $uid))->execute();
    };
    $log($ct, 'Application Received<br>Comments: zzq <script>alert(5)</script>', '2026-12-01 10:00:00');
    $log($ct, '<b>Confirmed</b>, Email Notification sent to - zzq <zzq@example.invalid> ( Response: 1 )', '2026-12-02 10:00:00');
    $log($ct, 'Status updated to Cancelled<br>Comments: zzq last', '2026-12-03 10:00:00');
    $log($ct + 1, 'zzq other application', '2026-12-03 11:00:00');

    $rows = dh_at_log_rows($ct);
    t_eq(count($rows), 3, 'rows of this application only');
    t_ok(strpos($rows[0][1], 'zzq last') !== FALSE, 'newest first (as before)');
    t_eq(count($rows[0]), 3, 'three columns: time, activity, user');
    $q = dh_at_log_rows("$ct' or '1'='1");
    t_ok(count($q) <= 3 && strpos(serialize($q), 'zzq other application') === FALSE, 'a quote in the id cannot widen the list');

    $out = dh_at_app_activity_html($ct);
    t_ok(strpos($out, '<h4>Activity Log</h4>') !== FALSE, 'heading is there');
    t_ok(strpos($out, '<script>alert(5)') === FALSE && strpos($out, '&lt;script&gt;alert(5)') !== FALSE, 'typed script shown as text');
    t_ok(strpos($out, 'Application Received<br>Comments:') !== FALSE, 'line break before the comment still works');
    t_ok(strpos($out, '<b>Confirmed</b>') !== FALSE, 'bold status still works');
    t_ok(strpos($out, 'zzq &lt;zzq@example.invalid&gt;') !== FALSE, 'address in <...> visible');
    t_ok(strpos($out, '<i>at</i>') === FALSE && strpos($out, 'zzq&lt;i&gt;at&lt;/i&gt;') !== FALSE, 'user name shown as text');
    t_ok(strpos($out, 'zzq other application') === FALSE, "another application's lines are left out");
    t_ok(strpos(dh_at_app_activity_html($ct + 2), '<table') === FALSE, 'no lines: heading only, no table (as before)');
  });
}

// Both pages use the shared builder.
$src = file_get_contents(DRUPAL_ROOT . '/sites/all/modules/dh_atportal/schedule.inc');
preg_match('/function show_at_application_form\(.*?\n}\n/s', $src, $m1);
preg_match('/function _get_at_app_activity\(.*?\n}\n/s', $src, $m2);
t_ok(!empty($m1[0]) && strpos($m1[0], 'dh_at_log_rows(') !== FALSE && strpos($m1[0], "l_module='Course-Teacher'") === FALSE,
  'AT Portal application page uses the shared builder');
t_ok(!empty($m2[0]) && strpos($m2[0], 'dh_at_app_activity_html(') !== FALSE, 'AT Scheduling log page uses the page builder');

t_done();
