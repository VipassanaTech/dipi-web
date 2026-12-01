<?php
// AT Portal: the Course Title a centre set (dh_course.c_description) with the course type below it (owner, 1 Dec 2026), on
// the Apply-for-AT-Seva search, the applied list, the Apply and View pages, the sit/serve list and My Courses.
// The title is plain text typed by a centre: one line, coded characters decoded, escaped, at most 70 characters in a list.
// Made-up data, always rolled back. Run: php7.4 sites/all/modules/dh_manageapp/tests/test-at-course-title.php
require __DIR__ . '/lib.php';

function tct_text($html) { return trim(preg_replace('/\s+/u', ' ', html_entity_decode(strip_tags($html), ENT_QUOTES, 'UTF-8'))); }

echo "The label\n";
if (!function_exists('dh_at_course_label')) { t_ok(FALSE, 'dh_at_course_label() exists'); t_done(); }
$ten = '10 Day Course';
foreach (array('no title' => '', 'NULL' => NULL, 'spaces' => '   ', 'only a line break' => "\r\n") as $k => $v)
  t_eq(dh_at_course_label($ten, $v), $ten, "L1 $k: only the type, as before");
foreach (array('10 Day Course', ' 10 day course ', '10 Days Course', '10-Day Course', 'Ten day course') as $v)
  t_eq(dh_at_course_label($ten, $v), $ten, "L2 the title says the same as the type ($v): one line");
t_eq(dh_at_course_label('10 Day Executive Course', '10 day executive course'), '10 Day Executive Course', 'L2 the same for another type');
$l = dh_at_course_label($ten, 'FOR ONLY MALES');
t_eq(tct_text($l), 'FOR ONLY MALES 10 Day Course', 'L3 a title: title first, then the type');
t_ok(preg_match('~^<span style="display:inline-block; vertical-align:top;"><b>FOR ONLY MALES</b> <span[^>]*display:block[^>]*>10 Day Course</span></span>$~', $l),
  'L4 title bold, type on its own line below, both in one block (on a phone the type stays under the title)');
t_eq(tct_text(dh_at_course_label($ten, 'Ten day course for Men And Women')), 'Ten day course for Men And Women 10 Day Course', 'L5 a title that adds words: both');
t_eq(tct_text(dh_at_course_label($ten, '3 Day Course')), '3 Day Course 10 Day Course', 'L6 another length of course in the title: both');
t_eq(dh_at_course_label('', 'Seva week'), '<b>Seva week</b>', 'L7 no type: the title alone, no empty line');
t_eq(dh_at_course_label(NULL, NULL), '', 'L8 neither: empty');
t_eq(tct_text(dh_at_course_label('Teenager Course', "Teen\r\nGirls\tCourse")), 'Teen Girls Course Teenager Course', 'L9 line breaks and tabs become spaces');
t_ok(strpos(dh_at_course_label('Children Course', 'Course for boys &amp; girls'), '<b>Course for boys &amp; girls</b>') !== FALSE, 'L10 a coded & shows as &');
foreach (array('typed' => '<img src=x onerror=alert(1)>', 'coded' => '&lt;img src=x onerror=alert(1)&gt;', 'quote' => '" onmouseover="x') as $k => $v) {
  $l = dh_at_course_label($ten, $v);
  t_ok(stripos($l, '<img') === FALSE && strpos($l, '" onmouseover') === FALSE && tct_text($l) === html_entity_decode($v, ENT_QUOTES, 'UTF-8') . ' 10 Day Course', "L11 HTML $k in a title is shown as text");
}
t_ok(strpos(dh_at_course_label('<i>x', ''), '<i>') === FALSE, 'L12 the type is escaped too');
$hi = str_repeat('धम्म सेवा ', 40);
$long = dh_at_course_label($ten, $hi);
preg_match('~<b>(.*?)</b>~u', $long, $m);
t_ok(isset($m[1]) && drupal_strlen($m[1]) <= 70 && drupal_substr($m[1], -1) === '…' && drupal_validate_utf8($m[1]), 'L13 a very long title: cut at 70 characters, whole letters, with …');
$l70 = str_repeat('x', 70);
t_ok(strpos(dh_at_course_label($ten, $l70), "<b>$l70</b>") !== FALSE, 'L14 70 characters: not cut');
t_eq(dh_at_course_title(" A\n&amp; B "), 'A & B', 'L15 the title as plain text');
t_eq(drupal_strlen(dh_at_course_title(str_repeat('y', 716))), 716, 'L16 ... never cut');

// The rows a list page gives to its table, and the page's own script.
function tct_list($fn, $centre) {
  drupal_static_reset('drupal_add_js');
  $fs = array('user_input' => array('from_date' => array('date' => date('Y-m-d')), 'to_date' => array('date' => date('Y-m-d', strtotime('+300 days'))),
    'location' => array("ce-$centre"), 'course-type' => NULL, 'application-status' => 'All'));
  $fn(array(), $fs);
  foreach (drupal_add_js() as $j)
    if (isset($j['type']) && $j['type'] == 'inline' && is_string($j['data']) && preg_match('~var dataset = (\[.*?\]);\r?\n~s', $j['data'], $m))
      return array('rows' => json_decode($m[1], TRUE), 'js' => $j['data'], 'json' => $m[1]);
  return array('rows' => NULL, 'js' => '', 'json' => '');
}
function tct_row($list, $start) { foreach ((array) $list['rows'] as $r) if ($r['start_date'] == date('d M y', strtotime($start))) return $r; return array(); }
function tct_confirm($form) {   // the text the button asks with, or FALSE when the script is not valid
  $o = isset($form['sub']['#attributes']['onclick']) ? $form['sub']['#attributes']['onclick'] : '';
  if (!preg_match('~^if\(!confirm\((".*")\)\)\{return false;\}$~s', $o, $m)) return FALSE;
  $t = json_decode($m[1]);
  return is_string($t) ? $t : FALSE;
}

t_in_txn(function () use ($ten) {
  $old_user = $GLOBALS['user'];
  $type = function ($name) { return (int) db_query("select td_id from dh_type_detail where td_type = 'course-type' and td_val1 = :n", array(':n' => $name))->fetchField(); };
  db_insert('dh_teacher')->fields(array('t_code' => 'ZZQ7', 't_gender' => 'M', 't_f_name' => 'Zzq', 't_l_name' => 'Titleteacher', 't_status' => 'Active',
    't_email' => 'zzqtest-title@example.invalid', 't_created_by' => 0, 't_updated_by' => 0))->execute();
  $tid = (int) db_query("select t_id from dh_teacher where t_code = 'ZZQ7' and t_gender = 'M'")->fetchField();
  $GLOBALS['user'] = (object) array('uid' => 0, 'name' => 'ZZQ7.M', 'roles' => array());
  $cen = t_make_centre();
  db_update('dh_center')->fields(array('c_mute' => 0))->condition('c_id', $cen)->execute();
  $day = function ($n) { return date('Y-m-d', strtotime("+$n days")); };
  $base = array('c_center' => $cen, 'c_combined_seat_course' => 0, 'c_at_m_count' => 2, 'c_at_m_conf' => 0, 'c_at_f_count' => 1, 'c_at_f_conf' => 0, 'c_status' => 'Open', 'c_enrol_date' => date('Y-m-d', strtotime('-5 days')),
    'c_status_om' => 'Open', 'c_status_of' => 'Open', 'c_status_nm' => 'Open', 'c_status_nf' => 'Open', 'c_status_svr_m' => 'Open', 'c_status_svr_f' => 'Open', 'c_comments' => 'Zzq note');
  $mk = function ($title, $start, $t, $over = array()) use ($base, $type, $day) {
    return t_make_course($over + array('c_description' => $title, 'c_start' => $day($start), 'c_end' => $day($start + 11), 'c_course_type' => $type($t)) + $base);
  };
  $plain = $mk('', 20, $ten);
  $males = $mk('FOR ONLY MALES', 40, $ten);
  $html = $mk('Zzq <b id=zzqx>bold</b> boys &amp; girls', 60, 'Children Course');
  $two = $mk("Teen\r\nGirls", 80, 'Teenager Course');
  $one = $mk('10 Day Course', 100, '1 Day Course', array('c_status_om' => 'Closed'));

  $check = function ($list, $p) use ($day, $ten) {
    t_ok(is_array($list['rows']) && count($list['rows']) == 5, "$p five courses in the list" . (is_array($list['rows']) ? '' : ' (no data)'));
    t_ok(preg_match('~data: "course_type", "title" : "Course" ~', $list['js']) && strpos($list['js'], '"title" : "Course Type"') === FALSE, "$p the column is called Course");
    $v = function ($n) use ($list, $day) { $r = tct_row($list, $day($n)); return isset($r['course_type']) ? $r['course_type'] : ''; };
    t_eq($v(20), $ten, "$p no title: the type, as before");
    t_eq(tct_text($v(40)), 'FOR ONLY MALES 10 Day Course', "$p title, then the type");
    t_eq(tct_text($v(60)), 'Zzq <b id=zzqx>bold</b> boys & girls Children Course', "$p HTML in a title is text");
    t_ok(strpos($list['json'], 'id=zzqx>') === FALSE && strpos($list['json'], 'course_title') === FALSE, "$p ... and the title as typed is nowhere in the page");
    t_eq(tct_text($v(80)), 'Teen Girls Teenager Course', "$p a line break becomes a space");
  };

  echo "Apply for AT-Seva: the search page\n";
  $list = tct_list('at_course_list_form', $cen);
  $check($list, 'A');
  t_ok(strpos(tct_row($list, $day(40))['apply-link'], "/at-portal/course-apply/$males") !== FALSE, 'A the Apply button is the same');

  echo "Sit / serve list\n";
  $list = tct_list('at_course_sit_list_form', $cen);
  $check($list, 'S');
  $r = tct_row($list, $day(100));
  t_ok(strpos($r['course_status'], 'New Male - N/A') !== FALSE, 'S the status column still goes by the type, not by the title');
  $r = tct_row($list, $day(60));
  t_ok(isset($r['course_name']) && strpos($r['course_name'], '<b') === FALSE && strpos($r['course_name'], '&lt;b id=zzqx&gt;') !== FALSE, 'S HTML in the name of the Apply box is text too');
  t_eq(array($r['course_id'], $r['center_id']), array($html, $cen), 'S the row still has the course and centre ids');

  echo "Apply page\n";
  $fs = array();
  $row = function ($form, $label) { foreach ($form['details']['#rows'] as $x) if ($x[0] === $label) return $x[1]; return NULL; };
  $f = apply_at_application_form(array(), $fs, $males);
  t_eq(array($row($f, 'Course Type'), $row($f, 'Course Title'), $row($f, 'Course Desctiption')), array($ten, 'FOR ONLY MALES', NULL), 'P type and "Course Title" (the misspelled row is gone)');
  t_eq(array($row($f, 'Course Comments'), $row($f, 'Center Name') !== NULL), array('Zzq note', TRUE), 'P the other rows are the same');
  t_eq($row(apply_at_application_form(array(), $fs, $plain), 'Course Title'), 'None', 'P no title: None, as before');
  t_eq($row(apply_at_application_form(array(), $fs, $html), 'Course Title'), 'Zzq &lt;b id=zzqx&gt;bold&lt;/b&gt; boys &amp; girls', 'P HTML in a title is text');
  $c = tct_confirm(apply_at_application_form(array(), $fs, $two));
  t_ok($c !== FALSE && strpos($c, 'Applying for ') === 0 && strpos($c, 'Teen Girls') !== FALSE, 'P a course name with a line break: the button still asks first');
  $c = tct_confirm(apply_at_application_form(array(), $fs, $males));
  t_ok($c !== FALSE && strpos($c, 'FOR ONLY MALES') !== FALSE, 'P an ordinary name: asks as before');

  echo "Applied list and View page\n";
  $ctid = array();
  foreach (array($plain, $males, $html, $two, $one) as $cid)
    $ctid[$cid] = (int) db_insert('dh_course_teacher')->fields(array('ct_course' => $cid, 'ct_teacher' => $tid, 'ct_status' => $cid == $plain ? 'Cancelled' : 'Confirmed', 'ct_type' => 'Conducting', 'ct_group' => 1, 'ct_created' => date('Y-m-d H:i:s'), 'ct_created_by' => 0, 'ct_updated' => date('Y-m-d H:i:s'), 'ct_updated_by' => 0))->execute();
  $list = tct_list('at_applied_courses_list_form', $cen);
  $check($list, 'B');
  t_ok(strpos(tct_row($list, $day(40))['apply-link'], '/at-portal/show-course-application/' . $ctid[$males]) !== FALSE, 'B the View button is the same');
  $f = show_at_application_form(array(), $fs, $ctid[$males]);
  t_eq(array($row($f, 'Course Type'), $row($f, 'Course Title'), $row($f, 'Course Desctiption')), array($ten, 'FOR ONLY MALES', NULL), 'V type and "Course Title"');
  t_eq($row(show_at_application_form(array(), $fs, $ctid[$html]), 'Course Title'), 'Zzq &lt;b id=zzqx&gt;bold&lt;/b&gt; boys &amp; girls', 'V HTML in a title is text');
  t_eq($row(show_at_application_form(array(), $fs, $ctid[$plain]), 'Course Title'), 'None', 'V no title: None');
  $c = tct_confirm(show_at_application_form(array(), $fs, $ctid[$two]));
  t_ok($c !== FALSE && strpos($c, 'Cancel Application for ') === 0 && strpos($c, 'Teen Girls') !== FALSE, 'V a course name with a line break: Cancel still asks first');
  db_update('dh_course_teacher')->fields(array('ct_status' => 'Cancelled'))->condition('ct_id', $ctid[$two])->execute();
  $c = tct_confirm(show_at_application_form(array(), $fs, $ctid[$two]));
  t_ok($c !== FALSE && strpos($c, 'ReApply for ') === 0, 'V ... and so does ReApply');
  db_update('dh_course_teacher')->fields(array('ct_status' => 'Confirmed'))->condition('ct_id', $ctid[$two])->execute();

  echo "My Courses\n";
  $page = at_view_my_courses();
  t_ok(strpos($page, '<th>Course</th>') !== FALSE && strpos($page, '<th>Course type</th>') === FALSE, 'M the column is called Course');
  t_ok(strpos(tct_text($page), 'FOR ONLY MALES 10 Day Course') !== FALSE, 'M title, then the type');
  t_ok(strpos($page, 'id=zzqx>') === FALSE && strpos($page, '&lt;b id=zzqx&gt;') !== FALSE, 'M HTML in a title is text');
  $c = at_view_course_load($males);
  $card = _at_course_card($c);
  t_ok(strpos(tct_text($card), 'FOR ONLY MALES') !== FALSE && strpos(tct_text($card), $ten) !== FALSE, 'M the course card has the title and the type');
  $c = at_view_course_load($one);
  t_ok(is_array($c) && strpos(_at_course_card($c), '<span class="at-cc-type">' . dh_at_course_label('1 Day Course', '10 Day Course') . '</span>') !== FALSE, 'M ... the same label as in the lists');
  db_update('dh_course')->fields(array('c_description' => ''))->condition('c_id', $males)->execute();
  t_ok(strpos(_at_course_card(at_view_course_load($males)), '<span class="at-cc-type">10 Day Course</span>') !== FALSE, 'M no title: the card as before');
  $GLOBALS['user'] = $old_user;
});
t_done();
