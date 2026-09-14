package SOMI::CLI::Check::LuaScript;

# load and perform simplest syntax validation for router lua scripts

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use File::Find;
use IO::Select;
use IPC::Open3;
use Symbol 'gensym';
use SOMI::Const;
use SOMI::Utils::File;

sub priority {
    return 11;
}

sub group {
    return 'router';
}

sub description {
    return 'lua scripts syntax validation';
}

sub _checkScript {
    my $self       = shift;
    my $scriptname = shift;
    my $script     = shift;

    return unless defined($script);

    my $test_cmd = "/usr/bin/luac -p -";

    my ( $cmd_in, $cmd_out, $cmd_err );
    $cmd_err = gensym;

    my $pid = open3( $cmd_in, $cmd_out, $cmd_err, $test_cmd );

    if ( !$pid ) {
        $self->warn( 'run luac', "failed to run luac for $scriptname: $!" );
    }
    else {

        print $cmd_in $script;

        close($cmd_in);

        my $select        = IO::Select->new( $cmd_out, $cmd_err );
        my $stdout_output = '';
        my $stderr_output = '';

        while ( my @ready = $select->can_read(120) ) {
            foreach my $handle (@ready) {
                if ( sysread( $handle, my $buf, 4096 ) ) {
                    if ( $handle == $cmd_out ) {
                        $stdout_output .= $buf;
                    }
                    else {
                        $stderr_output .= $buf;
                    }
                }
                else {
                    # EOF or error
                    $select->remove($handle);
                }
            }
        }
        if ( $select->count ) {
            $self->warn( 'script validation', "$scriptname: validation is timed out" );
            kill( 'TERM', $pid );
        }

        close($cmd_out);
        close($cmd_err);

        waitpid( $pid, 0 );
        my $child_exit_status = $? >> 8;

        if ($child_exit_status) {
            my $tmpbuf = "";
            for my $line ( split( /^/m, $stderr_output ) ) {
                if ( $line =~ /^.*luac.*stdin:(.+)$/ ) {
                    $tmpbuf .= $1;
                }
                else {
                    $tmpbuf .= $line;
                }
            }
            $stderr_output = $tmpbuf;
        }
        if ( $child_exit_status != 0 ) {
            $self->error( 'script validation', "$scriptname: $stderr_output" );
        }
    }
}

sub _checkScriptFile {
    my $self     = shift;
    my $filename = shift;

    my $script = SOMI::Utils::File::get_text($filename);

    if ( !defined($script) ) {
        $self->warn( 'load script', "failed to load script $filename" );
    }
    $self->_checkScript( $filename, $script );
}

sub run {
    my $self = shift;

    my @folders;
    my $f = SOMI::Const::SCRIPT_PATH . '/lib';
    push( @folders, $f ) if -d $f;

    $f = SOMI::Const::SCRIPT_PATH . '/users';
    push( @folders, $f ) if -d $f;

    return $self unless scalar(@folders);

    find(
        {
            wanted => sub {
                if ( $_ ne '.' && $_ ne '..' && -f $_ ) {
                    my $script_name = $_;
                    $self->_checkScriptFile($File::Find::name);
                }
            }
        },
        @folders
    );
    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::LuaScript

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
