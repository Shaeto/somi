use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::Alerts'); }

# этот тест требует запущенной среды СОМИ, это явно не тест модуля
# TODO: изменить логику тестирования или вынести наружу
# пока выключаю, 17.04.2026
if (0) {
use File::Basename;
use File::Temp qw/ tempfile tempdir /;
use Mojo::Log;
use Mojo::Loader qw(data_section load_class);
use SOMI::Const;

#########################

my $dirname = dirname(__FILE__);

my $tempdir = tempdir( 'unit.workers.t.XXXXXX', TMPDIR => 1, CLEANUP => 1 );
ok( $tempdir && -d $tempdir, "create tmp dir $tempdir" );
my $fpath = $tempdir . '/workers.test.xml';

my $stash_path = $tempdir . '/stash';

mkdir $stash_path;
ok( $stash_path && -d $stash_path, "create tmp stash path $stash_path" );

# important, in real life you don't need to use config_file parameter! just initialize it as my $ws = SOMI::Workers->new()
my $as = SOMI::Alerts->new( { log => Mojo::Log->new(), stash_path => $stash_path, config_file => "$dirname/workers.xml" } );

ok( $as, "open alerts manager" );

ok($as->run(), "run alerts");

my $aw1 = $as->worker('alert.uid.1');
ok($aw1, "load alert worker 1");
my ($msg, $code) = $aw1->status;
ok($msg eq "Hello World 1");

my $aw2 = $as->worker('alert.uid.2');
ok($aw2, "load alert worker 2");
($msg, $code) = $aw2->status;
ok($msg eq "Hello World 2");
}
done_testing();
