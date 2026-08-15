use strict;
use warnings;

use Test::More;

use SOMI::Test::Page;
use SOMI::UI::BootstrapPage;

my $page = SOMI::Test::Page::create_test_page('SOMI::UI::BootstrapPage');
ok($page);

my $html = $page->render('somi.widgets.app.change_password');
ok($html);

diag($html);

done_testing();
