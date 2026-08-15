use Test::More tests => 2;

BEGIN { use_ok('SOMI::Widgets::Util') }

ok(SOMI::Widgets::Util::perl_to_js( { hello => 'world!' } ) eq '{"hello":"world!"}');
