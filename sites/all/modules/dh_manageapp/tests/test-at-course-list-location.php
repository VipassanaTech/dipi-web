<?php
// AT Portal course lists (Apply-for-AT-Seva list and the sit/serve list): the "Centre / Country / Location / Place" box (owner, 16 Dec 2026).
// The box opened with an empty chip already chosen. Its country / state / city lists come from every centre; a centre
// whose state (or country, or city) is not in DIPI's lists gave an empty choice (value ''), and Drupal marks an empty
// choice as chosen when nothing is chosen. On prod 3 centres had such a state (85, 343, 364). Fix: no empty choices.
// Made-up data, always rolled back. Run: php7.4 sites/all/modules/dh_manageapp/tests/test-at-course-list-location.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  $old_user = $GLOBALS['user'];
  db_insert('dh_teacher')->fields(array('t_code' => 'ZZQ8', 't_gender' => 'M', 't_f_name' => 'Zzq', 't_l_name' => 'Locteacher', 't_status' => 'Active',
    't_email' => 'zzqtest-loc@example.invalid', 't_created_by' => 0, 't_updated_by' => 0))->execute();
  $GLOBALS['user'] = (object) array('uid' => 0, 'name' => 'ZZQ8.M', 'roles' => array());

  // A centre with a known (made-up) state and city. Made first: t_make_centre() copies the newest centre.
  $good = t_make_centre();
  $country = db_query("select c_country from dh_center where c_id = :c", array(':c' => $good))->fetchField();
  $sid = (int) db_insert('dh_state')->fields(array('s_country' => $country, 's_code' => 'ZQ1', 's_name' => 'Zzqstate'))->execute();
  $cid = (int) db_insert('dh_city')->fields(array('c_country' => $country, 'c_state' => 'ZQ1', 'c_name' => 'Zzqcity'))->execute();
  db_update('dh_center')->fields(array('c_mute' => 0, 'c_state' => 'ZQ1', 'c_city' => $cid))->condition('c_id', $good)->execute();
  // A centre with a state, country and city that DIPI does not know (like centres 85, 343, 364 on prod).
  $bad = t_make_centre();
  db_update('dh_center')->fields(array('c_mute' => 0, 'c_country' => 'ZZ', 'c_state' => 'Q9', 'c_city' => 999999999))->condition('c_id', $bad)->execute();

  foreach (array('at_course_list_form' => 'AT Seva list', 'at_course_sit_list_form' => 'sit/serve list') as $fn => $page) {
  echo "== $page\n";
  $fs = array('user_input' => array());
  $form = $fn(array(), $fs);
  $opts = isset($form['location']['#options']) ? $form['location']['#options'] : array();
  t_ok(is_array($opts) && isset($opts['Center'], $opts['Country'], $opts['State'], $opts['City']), "setup ($page): the box has its 4 groups");

  echo "No empty choice\n";
  $empty_key = $empty_label = array();
  foreach ($opts as $group => $list) foreach ((array) $list as $k => $v) {
    if ((string) $k === '' || preg_match('/^(ce|cy|st|ci)-$/', (string) $k)) $empty_key[] = $group;
    if (trim((string) $v) === '') $empty_label[] = $group;
  }
  t_eq(array_values(array_unique($empty_key)), array(), 'E1 no choice with an empty value in any group');
  t_eq(array_values(array_unique($empty_label)), array(), 'E2 no choice with an empty name in any group');
  $el = $form['location'];
  $el['#value'] = '';   // what Drupal gives a multiple box with nothing chosen
  $html = form_select_options($el);
  t_ok(strpos($html, 'selected') === FALSE, 'E3 when the page opens, nothing is chosen (no empty chip)');

  echo "Everything real is still there\n";
  t_ok(isset($opts['Center']["ce-$bad"]) && isset($opts['Center']["ce-$good"]), 'K1 both centres are in the Centre list (the one with unknown places too)');
  t_eq(isset($opts['State']["st-$sid"]) ? $opts['State']["st-$sid"] : NULL, 'Zzqstate', 'K2 a known state of a centre is listed');
  t_eq(isset($opts['City']["ci-$cid"]) ? $opts['City']["ci-$cid"] : NULL, 'Zzqcity', 'K3 a known city of a centre is listed');
  $cy = db_query("select concat('cy-', c_id) k, c_name from dh_country where c_code = :c", array(':c' => $country))->fetchAssoc();
  t_ok($cy && isset($opts['Country'][$cy['k']]), 'K4 a known country of a centre is listed');
  $all = (int) db_query("select count(distinct st.s_id) from dh_center c join dh_state st on (c.c_state = st.s_code and c.c_country = st.s_country)")->fetchField();
  t_eq(count($opts['State']), $all, 'K5 the State list has every known state of a centre, no more, no less');
  }

  $GLOBALS['user'] = $old_user;
});
t_done();
