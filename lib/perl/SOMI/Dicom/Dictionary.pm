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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
