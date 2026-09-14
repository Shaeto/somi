package SOMI::Math::ImageOrientation;
use strict;
use warnings;
use v5.10;

# imported from dcm4che

use constant obliquityThresholdCosineValue => 0.8;

##
# <p>Get a label describing the major axis from a unit vector (direction cosine) as found in ImageOrientationPatient.</p>
#
# <p>Some degree of deviation from one of the standard orthogonal axes is allowed before deciding no major axis applies and returning null.</p>
#
# @param   x
# @param   y
# @param   z
# @return        the string describing the orientation of the vector, or null if oblique
##

sub getMajorAxisFromPatientRelativeDirectionCosine {
    my ( $x, $y, $z ) = ( shift, shift, shift );
    my $axis;

    my $orientationX = $x < 0 ? "R" : "L";
    my $orientationY = $y < 0 ? "A" : "P";
    my $orientationZ = $z < 0 ? "F" : "H";

    my $absX = abs($x);
    my $absY = abs($y);
    my $absZ = abs($z);

    # The tests here really don't need to check the other dimensions,
    # just the threshold, since the sum of the squares should be == 1.0
    # but just in case ...

    if (   $absX > obliquityThresholdCosineValue
        && $absX > $absY
        && $absX > $absZ )
    {
        $axis = $orientationX;
    }
    elsif ($absY > obliquityThresholdCosineValue
        && $absY > $absX
        && $absY > $absZ )
    {
        $axis = $orientationY;
    }
    elsif ($absZ > obliquityThresholdCosineValue
        && $absZ > $absX
        && $absZ > $absY )
    {
        $axis = $orientationZ;
    }

    return $axis;
}

##
# <p>Get a label describing the axial, coronal or sagittal plane from row and column unit vectors (direction cosines) as found in ImageOrientationPatient.</p>
#
# <p>Some degree of deviation from one of the standard orthogonal planes is allowed before deciding the plane is OBLIQUE.</p>
#
# @param   rowX
# @param   rowY
# @param   rowZ
# @param   colX
# @param   colY
# @param   colZ
# @return        the string describing the plane of orientation, AXIAL, CORONAL, SAGITTAL or OBLIQUE
##

sub makeImageOrientationLabelFromImageOrientationPatient {
    my ( $rowX, $rowY, $rowZ, $colX, $colY, $colZ ) = ( shift, shift, shift, shift, shift, shift );
    my $label;
    my $rowAxis = getMajorAxisFromPatientRelativeDirectionCosine( $rowX, $rowY, $rowZ );
    my $colAxis = getMajorAxisFromPatientRelativeDirectionCosine( $colX, $colY, $colZ );
    if ( defined $rowAxis && defined $colAxis ) {
        if (   ( $rowAxis eq "R" || $rowAxis eq "L" )
            && ( $colAxis eq "A" || $colAxis eq "P" ) )
        {
            $label = "AXIAL";
        }
        elsif (( $colAxis eq "R" || $colAxis eq "L" )
            && ( $rowAxis eq "A" || $rowAxis eq "P" ) )
        {
            $label = "AXIAL";
        }
        elsif (( $rowAxis eq "R" || $rowAxis eq "L" )
            && ( $colAxis eq "H" || $colAxis eq "F" ) )
        {
            $label = "CORONAL";
        }
        elsif (( $colAxis eq "R" || $colAxis eq "L" )
            && ( $rowAxis eq "H" || $rowAxis eq "F" ) )
        {
            $label = "CORONAL";
        }
        elsif (( $rowAxis eq "A" || $rowAxis eq "P" )
            && ( $colAxis eq "H" || $colAxis eq "F" ) )
        {
            $label = "SAGITTAL";
        }
        elsif (( $colAxis eq "A" || $colAxis eq "P" )
            && ( $rowAxis eq "H" || $rowAxis eq "F" ) )
        {
            $label = "SAGITTAL";
        }
    }
    else {
        $label = "OBLIQUE";
    }
    return $label;
}

##
# <p>Get a PatientOrientation style string from a unit vector (direction cosine) as found in ImageOrientationPatient.</p>
#
# <p>Returns letters representing R (right) or L (left), A (anterior) or P (posterior), F (feet) or H (head).</p>
#
# <p>If the orientation is not precisely orthogonal to one of the major axes,
# more than one letter is returned, from major to minor axes, with up to three
# letters in the case of a "double oblique".</p>
#
# @param   x
# @param   y
# @param   z
# @return        the string describing the orientation of the vector
##

sub makePatientOrientationFromPatientRelativeDirectionCosine {
    my ( $x, $y, $z ) = ( shift, shift, shift );
    my @buffer = ();

    my $orientationX = $x < 0 ? "R" : "L";
    my $orientationY = $y < 0 ? "A" : "P";
    my $orientationZ = $z < 0 ? "F" : "H";

    my $absX = abs($x);
    my $absY = abs($y);
    my $absZ = abs($z);

    for ( my $i = 0 ; $i < 3 ; ++$i ) {
        if ( $absX > .0001 && $absX > $absY && $absX > $absZ ) {
            push @buffer, $orientationX;
            $absX = 0;
        }
        elsif ( $absY > .0001 && $absY > $absX && $absY > $absZ ) {
            push @buffer, $orientationY;
            $absY = 0;
        }
        elsif ( $absZ > .0001 && $absZ > $absX && $absZ > $absY ) {
            push @buffer, $orientationZ;
            $absZ = 0;
        }
        else {
            last;
        }
    }

    return join( ' ', @buffer );
}

sub max ($$) { $_[ $_[0] < $_[1] ] }
sub min ($$) { $_[ $_[0] > $_[1] ] }

sub getOrientation {

    # array ref
    my $imageOrientationArrayRef = shift;

    return undef
      unless $imageOrientationArrayRef
      && scalar( @{$imageOrientationArrayRef} ) >= 6;

    my $_imgRowCosx = $imageOrientationArrayRef->[0];
    my $_imgRowCosy = $imageOrientationArrayRef->[1];
    my $_imgRowCosz = $imageOrientationArrayRef->[2];
    my $_imgColCosx = $imageOrientationArrayRef->[3];
    my $_imgColCosy = $imageOrientationArrayRef->[4];
    my $_imgColCosz = $imageOrientationArrayRef->[5];

    my @imgOrientation = ();

    push @imgOrientation, makePatientOrientationFromPatientRelativeDirectionCosine( $_imgRowCosx, $_imgRowCosy, $_imgRowCosz );

    push @imgOrientation, makePatientOrientationFromPatientRelativeDirectionCosine( $_imgColCosx, $_imgColCosy, $_imgColCosz );

    my $plane = makeImageOrientationLabelFromImageOrientationPatient( $_imgRowCosx, $_imgRowCosy, $_imgRowCosz,
        $_imgColCosx, $_imgColCosy, $_imgColCosz );

    if ( $plane eq "SAGITTAL" ) {
        $imgOrientation[1] =~ s/H/S/g;
        $imgOrientation[1] =~ s/F/I/g;
    }

    my @labels = (
        substr( $imgOrientation[0], 0, min( length( $imgOrientation[0] ), 2 ) ),
        substr( $imgOrientation[1], 0, min( length( $imgOrientation[1] ), 2 ) )
    );

    return \@labels;
}

1;
__END__

=head1 NAME
SOMI::Math::ImageOrientation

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
