<?php
// App applications: the city lookup (owner, 19 Dec 2026). An application from the app holds the city NAME; DIPI
// finds its number by country + state + name, else by the PIN code, else adds the city. The typed country, state,
// city and PIN used to be pasted into the query, so a quote mark changed the query itself: a real city with an
// apostrophe failed, and typed database commands ran inside DIPI. Now they are given to the query as values.
// The centre application form got the same fix on 30 Nov (test-app-city-save.php).
// Only the lookup runs: no application is saved and nothing is sent. Made-up data, always rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-api-city-lookup.php
require __DIR__ . '/lib.php';

t_in_txn(function () {
  $city = function ($name, $state = 'Q1') {
    return (int) db_insert('dh_city')->fields(array('c_country' => 'ZZ', 'c_state' => $state, 'c_name' => $name))->execute();
  };
  $plain = $city('Zzqplain');
  $apos = $city("Zz'qian");
  $pin_city = $city('Zzqpin');
  $other_state = $city('Zzqplain', 'Q2');
  db_insert('dh_pin_code')->fields(array('pc_city' => $pin_city, 'pc_pin' => 'ZZQ0001', 'pc_place' => 'Zzq', 'pc_state_str' => '', 'pc_city_str' => ''))->execute();
  $cities = function () { return (int) db_query("select count(*) from dh_city")->fetchField(); };
  // The city number the lookup gives, or -1 when the lookup itself failed.
  $look = function ($name, $zip = '', $state = 'Q1') {
    try { return (int) _api_app_city_id('ZZ', $state, $name, $zip); }
    catch (Exception $e) { return -1; }
  };

  echo "Found by country + state + name\n";
  t_eq($look('Zzqplain'), $plain, 'plain name');
  t_eq($look('Zzqplain', '', 'Q2'), $other_state, 'the same name in another state is that state\'s city');
  t_eq($look("Zz'qian"), $apos, 'a name with an apostrophe');

  echo "\nFound by PIN when the name is not known\n";
  t_eq($look('Zzqunknown', 'ZZQ0001'), $pin_city, 'the PIN finds its city');

  echo "\nAdded when neither is known\n";
  $n = $cities();
  $new = $look("Zzq'new place", 'ZZQ9999');
  t_ok($new > 0 && !in_array($new, array($plain, $apos, $pin_city, $other_state)), 'a new city number');
  t_eq($cities(), $n + 1, 'one city added');
  t_eq(db_query("select c_name from dh_city where c_id = :c", array(':c' => $new))->fetchField(), "Zzq'new place", 'saved with the name as typed');

  echo "\nTyped database commands are only text\n";
  $got = $look("nomatch' or c_name='Zzqplain", 'ZZQ9998');
  t_ok($got > 0 && $got !== $plain && $got !== $other_state, 'a quote in the city does not pick out another city');
  $got = $look('Zzqunknown2', "x' or pc_pin='ZZQ0001");
  t_ok($got > 0 && $got !== $pin_city, 'a quote in the PIN does not pick out another city');
});

t_done();
