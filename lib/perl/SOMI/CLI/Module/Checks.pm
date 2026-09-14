package SOMI::CLI::Module::Checks;

use strict;
use warnings;

use Mojo::Loader qw(data_section find_modules load_class);
use SOMI::Model::Router;

use IO::Select;
use IPC::Open3;
use Symbol 'gensym';

my $lex = [
    'check' => {
        -handler => \&check,
        -desc    => 'new check system health',
        format   => [ 'text', 'html',     'json' ],
        group    => [ 'all',  'security', 'information', 'dicom', 'hl7' ]
    }
];

sub getlex {
    return $lex;
}

sub _print_check_results {
    my $res = shift;

    my $output;

    $output = ' [';
    my $started = 0;
    foreach my $r ( @{$res} ) {
        if ($started) {
            $output .= "\n";
        }
        else {
            $started = 1;
        }
        $output .= $r->[0] . ': ' . $r->[1];
    }
    $output .= "]\n";
    return $output;
}

sub check {
    my $cli    = shift;
    my $params = shift || {};

    my $results = {};
    $results->{version} = '0.1';
    $results->{time}    = time;

    my @modules;
    my $output = '';

    for my $module ( find_modules 'SOMI::CLI::Check' ) {

        # Load them safely
        my $e = load_class $module;
        if ( ref $e ) {
            $results->{$module}->{failed} = $e;
            $cli->error(qq{Loading "$module" failed: $e});
        }
        else {
            push @modules, { name => $module, priority => $module->priority };
        }
    }

    my $format = $params->{format} || 'text';

    my ( $num_tests, $num_ok, $num_warn, $num_fail ) = ( 0, 0, 0 );

    foreach my $module_class_rec ( sort { $a->{priority} <=> $b->{priority} } @modules ) {
        my $module = $module_class_rec->{name};
        $results->{$module} = {};

        my $module_group       = $module->group;
        my $module_description = $module->description;
        my $module_priority    = $module->priority;

        $results->{$module}->{group}       = $module_group;
        $results->{$module}->{description} = $module_description;
        $results->{$module}->{priority}    = $module_priority;

        my $t = $module->new($cli);
        if ( ref $t ) {
            $t->run();
            my $errors = $t->error;
            my $warns  = $t->warn;
            my $infos  = $t->info;

            $num_tests++;
            $num_ok++ if scalar( @{$warns} ) == 0 && scalar( @{$errors} ) == 0;
            $num_warn += scalar( @{$warns} );
            $num_fail += scalar( @{$errors} );

            if ( $format ne 'json' && $format ne 'html' ) {
                $output .= $module_description . ' - ';
                if ( scalar( @{$infos} ) == 0 && scalar( @{$warns} ) == 0 && scalar( @{$errors} ) == 0 ) {
                    $output .= 'ok';
                }
                elsif ( scalar( @{$warns} ) == 0 && scalar( @{$errors} ) == 0 ) {
                    $output .= 'ok with info';
                    $output .= _print_check_results($infos);
                }
                else {
                    if ( scalar( @{$errors} ) ) {
                        $output .= 'error';
                        $output .= _print_check_results($errors);
                    }

                    if ( scalar( @{$warns} ) ) {
                        $output .= 'warning';
                        $output .= _print_check_results($warns);
                    }
                }
                $output .= "\n";
            }
            else {
                $results->{$module}->{error} = $errors;
                $results->{$module}->{warn}  = $warns;
                $results->{$module}->{info}  = $infos;
                $results->{$module}->{time}  = time;
            }
            $t = undef;
        }
        else {
            $cli->error(qq{Initialising "$module" failed: $module});
            $results->{$module}->{failed} = "Failed to initialize class $module";
        }

    }

    if ( $format eq 'json' ) {
        require JSON;
        my $json = JSON->new;

        $results->{serial}       = SOMI::Model::Router::serial;
        $results->{version}      = SOMI::Model::Router::version;
        $results->{registration} = SOMI::Model::Router::registration;

        $output .= $json->encode($results);
    }
    elsif ( $format eq 'html' ) {
    }
    else {
        $output .= "$num_tests tests, $num_ok passed, $num_warn warnings, $num_fail tests failed\n";
    }

    return (1, $output);
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Checks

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
