use strict;
use warnings;

use Test::More;
use YAML::XS;

use SOMI::Const;
use SOMI::Test::Page;

my $page = SOMI::Test::Page::create_test_page;
ok($page);

diag( 'load widgets from ' . $page->widgets->root );

my @local_widget_ids = ();

# грузим список местных элементов
my $w = YAML::XS::LoadFile 'widget.yaml';
ok($w);

if ( ref($w) eq 'HASH' && exists( $w->{widget} ) ) {
    if ( ref( $w->{widget} ) eq 'HASH' ) {

        # описание для одного элемента
        push @local_widget_ids, $w->{widget}->{name};
    }
    elsif ( ref( $w->{widget} ) eq 'ARRAY' ) {

        # описание нескольких элементов
        foreach my $wi ( @{ $w->{widget} } ) {
            push @local_widget_ids, $wi->{name};
        }
    }
}

# если в среде окружения прописана переменная WIDGET то будем тестировать только этот элемент
my $wanted_widget = $ENV{'WIDGET'};

foreach my $wid (@local_widget_ids) {
    next unless !defined($wanted_widget) || $wid eq $wanted_widget;
    my $html = $page->render($wid);
    ok($html);
    diag($html);
}

done_testing();
