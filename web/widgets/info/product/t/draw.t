use strict;
use warnings;

use Test::More;

use SOMI::Test::Page;

my $page = SOMI::Test::Page::create_test_page();
ok($page);

my $html = $page->render('somi.widgets.info.product');
ok($html);

diag($html);

done_testing();
