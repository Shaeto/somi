package SOMI::Untaint;

use strict;
use warnings;

use SOMI::Const;
use Cwd 'abs_path';

# validate against web files location (/usr/share/novoscript/web for linux)
sub untaint_web_path {
    my $path     = shift;
    my $def_path = shift;    # optional

    return untaint_path( $path, SOMI::Const::WEB_PATH, $def_path );
}

# validate against somi conf and state files location (/var/lib/novoscript for linux)
sub untaint_varlib_path {
    my $path     = shift;
    my $def_path = shift;    # optional

    return untaint_path( $path, SOMI::Const::VAR_LIB_PATH, $def_path );
}

# validate against somi data storage location (/var/novoscript for linux)
sub untaint_data_path {
    my $path     = shift;
    my $def_path = shift;    # optional

    return untaint_path( $path, SOMI::Const::VAR_PATH, $def_path );
}

# validate against somi temporary files location (/var/run/novoscript for linux)
sub untaint_tmp_path {
    my $path     = shift;
    my $def_path = shift;    # optional

    return untaint_path( $path, SOMI::Const::TMP_PATH, $def_path );
}

# validate against somi log files location (/var/log/novoscript for linux)
sub untaint_log_path {
    my $path     = shift;
    my $def_path = shift;    # optional

    return untaint_path( $path, SOMI::Const::LOG_PATH, $def_path );
}

# general validation of file path to make sure it lies under specific folder
sub untaint_path {

    # checking path
    my $path = shift;

    # scalar or ref to ARRAY
    my $constraint = shift;

    # default value to return if $path is not secure
    my $def_path = shift;

    return $def_path unless defined($path) && defined($constraint);

    if ( $path =~ /^([-\@\w\.\,\;\=\/\\_\+\"\'\%]+)$/ ) {
        $path = $1;
    }
    else {
        return $def_path;
    }

    my $abs_path = abs_path($path);
    return $def_path unless defined($abs_path) && length($abs_path);

    if ( ref($constraint) eq 'ARRAY' ) {
        for ( my $i = scalar( @{$constraint} ) - 1 ; $i >= 0 ; $i-- ) {
            my $abs_c_path = abs_path( $constraint->[$i] ) || $constraint->[$i];
            return $path if index( $abs_path, $abs_c_path ) == 0;
        }
    }
    else {
        my $abs_c_path = abs_path($constraint) || $constraint;

        return $path if index( $abs_path, $abs_c_path ) == 0;
    }

    return $def_path;
}

# untaint the general command line parameter
# allow alphanum characters and some symbols only
sub untaint_param {
    my $param = shift;

    $param =~ s/[^0-9a-zA-Z\.\,\"\'\\\-\+_\\\!\@\#\$\%\^\&\*\(\)\{\}\:\;\<\>\?\/]+//g;
    $param =~ s/([\\\"\$\&\(\)\{\}])/\\$1/g;

    return $param;
}

1;

=pod

=encoding utf8
  
=head1 NAME
  
SOMI::Untaint - untaint file paths, scalars
 
=head1 SYNOPSIS

\#!/usr/bin/perl -T

use strict;
use warnings;

use SOMI::Const;
use SOMI::Untaint;

use CGI;

my $q = CGI->new;

my $file_path = SOMI::Untaint::untaint_path(SOMI::Const::WEB_PATH . '/' . $q->param('myparam'), SOMI::Const::WEB_PATH);
if (defined($file_path)) {
    if (open(my $fh, '<', $file_path)) {
	....
    }
} else {
    # report about problem
}

my $file_path2 = SOMI::Untaint::untaint_path('/usr/share/' . $q->param('myparam2'), [ '/usr/share/novoscript/', '/usr/share/locale/' ] );

=cut
__END__

=head1 NAME
SOMI::Untaint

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
