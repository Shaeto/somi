use strict;
use warnings;

use Test::More;
use File::Temp qw/ :POSIX /;

my $tests => 0;

BEGIN { use_ok('SOMI::Workers') }

use Data::Dumper;
use File::Basename;
use File::Temp qw/ tempfile tempdir /;
use Mojo::Log;
use SOMI::Const;

#########################

my $dirname = dirname(__FILE__);

# этот тест требует запущенной среды СОМИ, это явно не тест модуля
# TODO: изменить логику тестирования или вынести наружу
# пока выключаю, 17.04.2026
if (0) {
my $tempdir = tempdir( 'unit.workers.t.XXXXXX', TMPDIR => 1, CLEANUP => 1 );
ok( $tempdir && -d $tempdir, "create tmp dir $tempdir" );
my $fpath = $tempdir . '/workers.test.xml';

my $stash_path = $tempdir . '/stash';

mkdir $stash_path;

ok( $stash_path && -d $stash_path, "create tmp stash path $stash_path" );

# important, in real life you don't need to use config_file parameter! just initialize it as my $ws = SOMI::Workers->new()
my $ws = SOMI::Workers->new( { log => Mojo::Log->new(), stash_path => $stash_path, config_file => "$dirname/workers.xml" } );

#my $ws = SOMI::Workers->new();

ok( $ws, "open workers database" );

diag( "Number of workers: " . $ws->num );

# dump workers
for ( my $i = 0 ; $i < $ws->num ; $i++ ) {
    ok( $ws->uid($i) );
    diag(   "Worker #$i config: uid = '"
          . $ws->uid($i)
          . "', name='"
          . $ws->name($i)
          . "', type='"
          . $ws->type($i)
          . "', class='"
          . $ws->class($i)
          . "', schedule="
          . $ws->schedule($i) );

    # ok now dump worker config parameters
    foreach my $pname ( keys( %{ $ws->params($i) } ) ) {
        my $c = $ws->params($i)->{$pname};
        my $s = "$pname={ type=" . $c->{type} . ", description='" . $c->{description} . "', value='" . $c->{value} . "'}";

        diag("Worker #$i params: $s");
    }

    # print last alert status
    # get worker uid
    my $uid = $ws->uid($i);

    my ( $msg, $code ) = $ws->worker($uid)->status;
    diag("Worker status: \"$msg\" with code \"$code\"");
}

# now change workers and save back to storage
for ( my $i = 0 ; $i < $ws->num ; $i++ ) {
    my $uid = $ws->uid($i);

    diag("change and save worker #$i:$uid");

    # important note: change method requires UID, not an record id
    # do not use config_file in real code !!!
    ok(
        $ws->change(
            $uid,
            {
                config_file => $fpath,
                enabled     => 0,
                config      => { interval => 300, value => 666, mailto => 'test@novoscript.ru', mail => '2' }
            }
        ),
        "change and save worker #i:$uid"
    );
}

undef $ws;

# read new workers.xml back and validate it
# do not use config_file in real code !!!
my $ws2 = SOMI::Workers->new( { log => Mojo::Log->new(), stash_path => $stash_path, config_file => "$dirname/workers.xml" } );

ok($ws2);

ok( $ws2->schedule(0) == 1 );
diag(Dumper($ws2->params(0)));
ok( $ws2->params(0)->{interval}->{value} == 300 );
ok( $ws2->params(0)->{value}->{value} == 666 );
ok( $ws2->params(0)->{mailto}->{value} eq 'test@novoscript.ru' );
ok( $ws2->params(0)->{mail}->{value} == 2 );

my $fn = tmpnam();
diag("store workers to $fn");
ok($ws2->write_workers($fn), 'store workers');

# read workers from the temporary file and validate it
# do not use config_file in real code !!!
my $ws3 = SOMI::Workers->new( { log => Mojo::Log->new(), config_file => $fn } );
ok($ws3);
ok($ws2->num == $ws3->num);
}

done_testing();
