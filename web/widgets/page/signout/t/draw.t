use strict;
use warnings;

use Test::More;

use SOMI::Test::Page;
use SOMI::UI::BootstrapPage;

my $page = SOMI::Test::Page::create_test_page('SOMI::UI::BootstrapPage');
ok($page);

$page->head(meta => { 'http-equiv' => 'refresh', content => '10; URL=/' });

my $html = $page->render('somi.widgets.page.signout');
ok($html);

diag($html);

done_testing();
