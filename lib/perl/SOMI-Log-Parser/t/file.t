use Time::Local;
use Test::More tests => 11;

#use Test::LeakTrace;

BEGIN { use_ok('SOMI::Logs::Parser') };

use File::Basename;

my $dirname = dirname(__FILE__);

my $l = SOMI::Logs::Parser->new();
ok($l);

#leaktrace {
{
  my @a;
  ok($l->ParseFile("$dirname/test.log.dat", { lvl => '*' }, \@a ) && scalar(@a) == 33);
}# -verbose;

#leaktrace {
{
  my @a;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { on_message => sub { my $m = $_[0]->{ m }; ++$cnt; 0 } }, \@a ));
  ok($cnt == 33 && scalar(@a) == 0);
}# -verbose;

#leaktrace {
{
  my @a;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { on_message => sub { my $m = $_[0]->{ m }; ++$cnt; 1 } }, \@a ));
  ok($cnt == 33 && scalar(@a) == 33);
}# -verbose;

#leaktrace {
{
  my %h;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { limit => 10, on_message => sub { my $m = $_[0]->{ m }; ++$cnt; 1 } }, \%h ));

  # вычисляем смещение текущей временной зоны в секундах от UTC
  my $now = time;
  my $offset_in_seconds = timelocal(localtime($now)) - timelocal(gmtime($now));

  ok($cnt == 10 && exists($h{data}) && scalar(@{$h{data}}) == 10 && exists($h{limit_exceed_time}) && $h{limit_exceed_time} == 1569599198630 + (10800 - $offset_in_seconds)*1000);
}# -verbose;

{
  my %h;
  my $cnt = 0;
  ok($l->ParseFile("$dirname/test.log.dat", { limit => 10, lvl => 1, on_message => sub { my $m = $_[0]->{ m }; ++$cnt; 1 } }, \%h ));
  ok($cnt == 3);
  diag($cnt);
}# -verbose;
