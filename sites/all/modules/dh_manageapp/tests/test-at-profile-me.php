<?php
// AT Portal "My Profile" (at-portal/address-book/edit/me) for a login that is not an AT's own (<teacher code>.<gender>):
// it used to run "select * from dh_teacher where t_id=" with nothing after it and crash (server error). It now says
// "This option is only available for AT" and goes back to the AT Portal, like the other AT-only pages, and the teacher
// row is read with the id sent as a value.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-at-profile-me.php
// The page itself redirects (ends the request), so its behaviour is checked end to end; this test checks the code.
require __DIR__ . '/lib.php';

echo "AT Portal My Profile for a login that is not an AT\n";

$rf = new ReflectionFunction('dh_manage_at');
$body = implode('', array_slice(file($rf->getFileName()), $rf->getStartLine() - 1, $rf->getEndLine() - $rf->getStartLine() + 1));
t_ok(strpos($body, 't_id=$at_id') === FALSE, 'dh_manage_at reads the teacher row with the id sent as a value');
$me = substr($body, 0, (int) strpos($body, 'switch'));
t_ok(preg_match('/if\s*\(\s*!\s*\$at_id\s*\)/', $me) === 1, 'the "me" branch stops when the login matches no teacher');
t_ok(strpos($me, 'This option is only available for AT') !== FALSE && strpos($me, 'drupal_goto("at-portal")') !== FALSE,
  'it says the page is only for ATs and goes back to the AT Portal');

t_done();
