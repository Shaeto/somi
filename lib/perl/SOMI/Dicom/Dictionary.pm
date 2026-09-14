package SOMI::Dicom::Dictionary;

# класс для работы с DICOM словарём
# ВНИМАНИЕ, это временная реализация предназначеная для тестовых утилит, не для серверного использования!

use strict;
use warnings;

use Mojo::File;

#### Class Methods ####

sub new {
    my $class  = shift;
    my $params = $_[0] // {};

    my $self = { _path => $params->{path} // '/usr/share/dcmtk/dicom.dic' };

    bless $self, ref $class || $class;
    return $self;
}

sub _load {
    my $self = shift;

    my $dict = {};

    my $file   = Mojo::File->new( $self->{_path} );
    my $handle = $file->open('<');
    while ( my $line = $handle->getline ) {
        chomp $line;
        next unless $line =~ /^\(([0-9A-F\-]{4,}),([0-9A-F\-]{4,})\)\s+([a-zA-Z]{2})\s+(\w+)\s+([0-9n\-]+)\s+([\w\/]+)$/;

        my ( $group, $element, $vr, $name, $vm, $version ) = ( $1, $2, $3, $4, $5, $6 );
        my $info = { tag => "($group,$element)", name => $name, vr => $vr, vm => $vm, version => $version };

        if ( $group =~ /^([0-9A-F]+)-([0-9A-F]+)$/ ) {
            $info->{group}  = hex($1);
            $info->{group2} = hex($2);
        }
        else {
            $info->{group} = hex($group);
        }

        if ( $element =~ /^([0-9A-F]+)-([0-9A-F]+)$/ ) {
            $info->{element}  = hex($1);
            $info->{element2} = hex($2);
        }
        else {
            $info->{element} = hex($element);
        }

        $dict->{"($group,$element)"} = $info;
    }
    $self->{_dict} = $dict;

    return $self;
}

sub dict {
    my $self = shift;

    $self->_load unless exists( $self->{_dict} );

    return $self->{_dict};
}

sub _find {
    my $self    = shift;
    my $group   = shift;
    my $element = shift;

    my $dict = $self->dict;

    foreach ( values(%$dict) ) {
        if ( exists( $_->{group2} ) ) {
            next unless ( $group >= $_->{group} );
            next unless ( $group <= $_->{group2} );
        }
        else {
            next unless ( $group == $_->{group} );
        }

        if ( exists( $_->{element2} ) ) {
            next unless ( $element >= $_->{element} );
            next unless ( $element <= $_->{element2} );
        }
        else {
            next unless ( $element == $_->{element} );
        }

        return $_;
    }
}

sub vr {
    my $self    = shift;
    my $group   = shift;
    my $element = shift;

    my $tag = $self->_find($group, $element);

    return $tag->{ vr } if defined($tag);
}

1;
__END__

=head1 NAME
SOMI::Dicom::Dictionary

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
