use strict;
use warnings;

use Test::More;

use SOMI::Const;
use SOMI::Test::Element;

my $elm = SOMI::Test::Element::create_test_element();
ok(defined($elm));

diag('load widgets from ' . $elm->widgets->root);

my $html = $elm->render('somi.widgets.config.general.settings');
ok($html);
diag($html);

done_testing();
