use strict;
use warnings;

use Test::More;

use SOMI::Const;
use SOMI::Test::Page;
use SOMI::UI::BootstrapPage;

my $page = SOMI::Test::Page::create_test_page('SOMI::UI::BootstrapPage');
ok($page);

diag('load widgets from ' . $page->widgets->root);

my $html = $page->render('somi.widgets.config.clientAccountTable.list');
ok($html);
diag($html);

$html = $page->render('somi.widgets.config.clientAccountTable.view');
ok($html);
diag($html);

$html = $page->render('somi.widgets.config.clientAccountTable.add');
ok($html);
diag($html);

$html = $page->render('somi.widgets.config.clientAccountTable.modify');
ok($html);
diag($html);

done_testing();
