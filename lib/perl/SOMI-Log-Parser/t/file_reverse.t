use Test::More tests => 11;

#use Test::LeakTrace;

BEGIN { use_ok('SOMI::Logs::Parser') };

use File::Basename;

my $dirname = dirname(__FILE__);

my $l = SOMI::Logs::Parser->new();
ok($l);

#leaktrace {
{
#  diag("\n\nTEST\n");
  my @a;
  $l->ParseFile("$dirname/test.log.dat", { backward => 1, lvl => '*' }, \@a );
  my $n = scalar(@a);
#  diag("Out $n @a\n");
  ok( $n == 33 );
} # -verbose;

#leaktrace {
{
  my @a;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { backward => 1, on_message => sub { ++$cnt; 0 } }, \@a ));
  ok($cnt == 33 && scalar(@a) == 0);
} # -verbose;

#leaktrace {
{
  my @a;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { backward => 1, on_message => sub { ++$cnt; 1 } }, \@a ));
  ok($cnt == 33 && scalar(@a) == 33);
} # -verbose;

#leaktrace {
{
  my %h;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { backward => 1, limit => 10, on_message => sub { ++$cnt; 1 } }, \%h ));
#  my $t = $h{limit_exceed_time};
#  diag("TIM $t\n");
#  ok($cnt == 10 && exists($h{data}) && scalar(@{$h{data}}) == 10 && exists($h{limit_exceed_time}) && $h{limit_exceed_time} == 1570097329448);
  ok($cnt == 10 && exists($h{data}) && scalar(@{$h{data}}) == 10 && exists($h{limit_exceed_time}));
} # -verbose;

{
  my %h;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { backward => 1, limit => 10, lvl => 1, on_message => sub { ++$cnt; 1 } }, \%h ));
  ok($cnt == 3);
  diag($cnt);
} # -verbose;
