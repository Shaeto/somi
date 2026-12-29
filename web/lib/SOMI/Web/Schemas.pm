package SOMI::Web::Schemas;

# база информации из моделей данных конфигурации СОМИ

use strict;
use warnings;

use parent 'SOMI::Base';

use SOMI::Const;
use SOMI::Utils::File;

use JSON;
use Cwd qw(abs_path);
use File::Basename qw(dirname);

### методы класса

sub new {
    my $class = shift;
    my $self = $class->SUPER::new(@_);

    $self->_read_scalars if defined($self);

    return $self;
}

# чтение свойств скаляров
sub _read_scalars {
    my $self = shift;

    return $self->{_scalars} if exists( $self->{_scalars} ) && defined( $self->{_scalars} );

    my $schema_folder = $ENV{'SOMI_SCHEMAS_PATH'} // ( SOMI::Const::SHARE_PATH . "/schemas");
    my $schema_filename = "$schema_folder/scalars.json";

    if (! -f $schema_filename) {
        if ($self->test_env) {
            my $module_path = abs_path(__FILE__);
            my $module_dir  = dirname($module_path);
            $schema_folder = "$module_dir/../../../../schemas";
            $schema_filename = "$schema_folder/scalars.json";
        }
    }

    my $schema_data =
      SOMI::Utils::File::get_text( $schema_filename );
    return undef unless defined($schema_data);

    my $json_engine = JSON->new->utf8;
    my $schema;

    eval { $schema = $json_engine->decode($schema_data); };
    return undef if ($@);

    $self->{_scalars} = $schema;
    return $schema;
}

# возвращает тип данных значения запрошенного свойства или undef
sub type {
    my $self = shift;
    my $name = shift;

    return undef unless defined($name);

    if ( exists( $self->{_scalars} ) && exists( $self->{_scalars}->{properties} ) ) {
        my $prop = $self->{_scalars}->{properties}->{$name};
        return undef unless defined($prop) && exists( $prop->{type} );
        return $prop->{type};
    }
}

# возвращает единицы измерения данных значения запрошенного свойства
sub units {
    my $self = shift;
    my $name = shift;

    return undef unless defined($name);

    if ( exists( $self->{_scalars} ) && exists( $self->{_scalars}->{properties} ) ) {
        my $prop = $self->{_scalars}->{properties}->{$name};
        return undef unless defined($prop) && exists( $prop->{units} );
        return $prop->{units};
    }
}

# возвращает значение запрошенного свойства по умолчанию
sub default {
    my $self = shift;
    my $name = shift;

    return undef unless defined($name);

    if ( exists( $self->{_scalars} ) && exists( $self->{_scalars}->{properties} ) ) {
        my $prop = $self->{_scalars}->{properties}->{$name};
        return undef unless defined($prop) && exists( $prop->{default} );
        return $prop->{default};
    }
}

1;
__END__

=head1 NAME
SOMI::Web::Schemas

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
