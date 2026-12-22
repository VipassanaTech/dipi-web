<?php
// Centre settings page (owner, 22 Dec 2026): the "Identifier" and QR code under the centre name are removed, with
// the two pieces of code only they used (simple_crypt() and inc/qrcode.inc). The only thing that ever read that code,
// api-address-proof.php on the applicant site, has been blocked since 22 Dec 2026, and the page wrote a new picture
// into a folder the web server can write to on every view.
// Only builds the page's form for a real centre: nothing is saved, nothing is sent.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-centre-qr-removed.php
require __DIR__ . '/lib.php';

$c = (int) db_query("select c_id from dh_center where c_id > 0 order by c_id limit 1")->fetchField();
$row = db_query("select * from dh_center c left join dh_center_setting cs on c.c_id = cs.cs_center where c.c_id = :c", array(':c' => $c))->fetchAssoc();
$_GET['q'] = "centre/$c/edit";  // the form reads the centre id from the path, as on the real page
$module = DRUPAL_ROOT . '/' . drupal_get_path('module', 'dh_manageapp');
$png = "$module/cache/centre-$c.png";
$had_png = file_exists($png);
$png_time = $had_png ? filemtime($png) : 0;

$form_state = array();
$form = dh_ma_centre_form(array(), $form_state, $row);
$name = isset($form['Centre Details']['c_name']) ? $form['Centre Details']['c_name'] : array();
$suffix = isset($name['#suffix']) ? (string) $name['#suffix'] : '';

echo "The centre name has no Identifier or QR code under it\n";
t_ok(strpos($suffix, 'Identifier') === FALSE, 'no Identifier text');
t_ok(stripos($suffix, '<img') === FALSE, 'no QR picture');
t_eq(isset($name['#default_value']) ? $name['#default_value'] : NULL, $row['c_name'], 'the centre name field is still there with the name');

echo "\nNo picture written, and the QR code pieces are gone\n";
clearstatcache();
t_ok(file_exists($png) === $had_png && (!$had_png || filemtime($png) === $png_time), 'no QR picture file written');
t_ok(!function_exists('simple_crypt'), 'simple_crypt() is gone');
t_ok(!class_exists('QRcode', FALSE), 'the QR code library is not loaded');
t_ok(!file_exists("$module/inc/qrcode.inc"), 'inc/qrcode.inc is removed');
t_done();
