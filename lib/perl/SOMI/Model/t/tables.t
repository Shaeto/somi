use Test::More tests => 28;

use Cwd 'abs_path';
use File::Basename;
use File::Temp qw/ tempfile tempdir /;

BEGIN { use_ok('SOMI::Model::Tables') }

#########################
my $cwd = dirname(abs_path($0));
my $table_path = $cwd . "/tables";

my $nx = SOMI::Model::Tables->new({table_path => "abcd"});
is($nx, undef, 'load tables');

my $tables = SOMI::Model::Tables->new({table_path => $table_path});
ok($tables, 'load tables');

is($tables->num(), 2, 'count tables' );

my $nn = $tables->name('4b05cad94c085975ba71f3ca5bf');
is($nn, undef, "find by invalid hash");

my $name = $tables->name('4b05cad94c085975ba71f3ca5bfcf1c89a070d3b2b044c23bbe671d74980939d');
ok($name, "find by hash");
is($tables->hash($name), '4b05cad94c085975ba71f3ca5bfcf1c89a070d3b2b044c23bbe671d74980939d', 'check hash');

is($name, 'TEST12345', 'check hash name');

my $n1 = $tables->name(0);
ok($n1, 'get name by index0');
my $n2 = $tables->name(1);
ok($n2, 'get name by index1');

ok($n1 le $n2, 'check sorting');

my $t = $tables->table($name);
ok($t, 'load table');
is($t->num(), 32, 'rows count');

my $r = $t->rows();
is(scalar @{$r}, 32, 'get data');

my $r1 = $t->rows({limit => 10});
is(scalar @{$r1}, 10, 'get data');

my $r2 = $t->rows({start => 15, limit => 10});
is(scalar @{$r2}, 10, 'get data');

my $r3 = $t->rows({start => 30, limit => 10});
is(scalar @{$r3}, 2, 'get data');

my $r4 = $t->rows({text => 'P002'});
is(scalar @{$r4}, 8, 'get data');

my $csv = $t->csv();
ok($csv, 'get csv');

my $csv3 = $t->csv({start => 30, limit => 10});
ok($csv3, 'get csv3');

my $old_num = $tables->num();

my $nname = $tables->create('___test_table');
ok($nname, 'create table idx');

is($tables->num(), $old_num + 1, 'create check count');

my $nt = $tables->table($nname);
$nt->save($csv3);
is($nt->num(), 2, 'create table');

my $csvn = $nt->csv();
is($csv3, $csvn, 'create table content');

my $ut = $tables->table($nname);
$ut->save($csv);

is($ut->num(), 32, 'update table count');

my $csvu = $ut->csv();
isnt($csvn, $csvu, 'update table content old');
is($csvu, $csv, 'update table content new');

$tables->remove($nname);
is($tables->num(), $old_num, 'remove');
