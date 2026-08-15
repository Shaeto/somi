use Test::More tests => 3;

BEGIN { use_ok('SOMI::Utils::Execute') }

#########################

my ( $child_exit_status, $stdout_output, $stderr_output ) = SOMI::Utils::Execute::run('/usr/bin/perl -e "print STDERR \'Hello\'; print \'World!\'"');

ok($child_exit_status == 0 && defined($stderr_output) && $stderr_output eq 'Hello' && defined($stdout_output) && $stdout_output eq 'World!');

diag("$stderr_output $stdout_output");

( $child_exit_status, $stdout_output, $stderr_output ) = SOMI::Utils::Execute::run([ '/usr/bin/perl', '-e', 'print STDERR \'Hello\'; print \'World!\''] );

ok($child_exit_status == 0 && defined($stderr_output) && $stderr_output eq 'Hello' && defined($stdout_output) && $stdout_output eq 'World!');
