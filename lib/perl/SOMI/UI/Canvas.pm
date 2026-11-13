package SOMI::UI::Canvas;

use strict;
use warnings;

use parent 'SOMI::Base';

use Scalar::Util 'blessed';

sub new {
    my $self = shift->SUPER::new(@_);

    my $params = shift // {};

    return undef unless exists( $params->{widgets} );

    @{$self}{keys %$_} = values %$_ for {
        _id_seq => 0,
        _widgets => $params->{widgets},
        _actors  => []
    };

    return $self;
}

sub widgets {
    return shift->{_widgets};
}

# список ссылок на визуальные элементы загруженные в течении прорисовки данной сцены
# перезаполняется при каждом вызове draw(...)
sub actors {
    return shift->{_actors};
}

# уникальный идентификатор элемента для документа
sub _gen_id {
    my $self  = shift;
    my $name  = shift;

    my $id = $name;
    $id =~ tr/./-/;

    return $id . '-' . ++$self->{ _id_seq };
}

sub _draw {
    my $self    = shift;
    my $wname   = shift;
    my $page    = shift;
    my $wparams = shift;

    my ( $w, $msg );

    if ( blessed($wname) ) {

        # если вызывающие не хочет пересоздавать элемент и рисует его сразу передав указатель
        $w = $wname;
    }
    else {
        ( $w, $msg ) = $self->widgets->make( $wname, $wparams );

        if ( !defined($w) ) {
            $self->log->error("Failed to make widget $wname : $msg");
            return { widget => undef, puzzle => ["{{$wname>" . (defined($wparams) ? $wparams : '') . '}}'] };
        }

        # проверяем наличие идентификатора и если нет то формируем его
        $w->id($self->_gen_id($wname)) unless defined($w->id);

        push @{ $self->{_actors} }, $w;

        if ( $w->want_post_rendering ) {
            # $self->log->debug("$wname requested post rendering");
            return { widget => $w };
        }
    }

    my $r = $w->handle_draw($page);

    my $puzzle    = [];
    my $start_pos = 0;

    while ( $r =~ /\{\{([a-zA-Z0-9\._\-]+)>(.*)\}\}/g ) {
        my $pos            = pos($r);
        my $_widget_name   = $1;
        my $_widget_params = $2;
        my $_len           = length($&);

        if ( $pos > $start_pos ) {
            push @{$puzzle}, substr( $r, $start_pos, $pos - $_len - $start_pos );
        }
        $start_pos = $pos;

        push @{$puzzle}, $self->_draw( $_widget_name, $page, $_widget_params );
    }
    if ( $start_pos < length($r) ) {
        if ( $start_pos == 0 ) {
            push @{$puzzle}, $r;
        }
        else {
            push @{$puzzle}, substr( $r, $start_pos );
        }
    }

    return { widget => $w, puzzle => $puzzle };
}

sub draw {
    my $self    = shift;
    my $wname     = shift;
    my $page    = shift;
    my $wparams = shift;

    $self->{_actors} = [];

    return $self->_draw( $wname, $page, $wparams );
}

# окончательный этап отрисовки, шанс получают элементы имеющие в описании флаг 'post-rendering'
sub _post_draw {
    my $self    = shift;
    my $tree    = shift;
    my $page    = shift;

    return unless defined($tree->{widget});

    if ( $tree->{widget}->want_post_rendering ) {
        $tree->{puzzle} = $self->_draw( $tree->{widget}, $page )->{puzzle};
    }
    else {
        foreach my $p ( @{ $tree->{puzzle} } ) {
            if ( ref($p) eq 'HASH' ) {
                $self->_post_draw($p, $page);
            }
        }
    }
}

sub _render {
    my $self = shift;
    my $tree = shift;

    return "" unless defined($tree);

    my $r = '<!-- +++ ' . $tree->{widget}->name . " -->\n" if defined($tree->{widget});

    foreach my $p ( @{ $tree->{puzzle} } ) {
        if ( ref($p) eq 'HASH' ) {
            $r .= $self->_render($p);
        }
        else {
            $r .= $p;
        }
    }

    $r .= '<!-- --- ' . $tree->{widget}->name . " -->\n" if defined($tree->{widget});

    return $r;
}

sub render {
    my $self = shift;
    my $tree = shift;
    my $page    = shift;

    return "" unless defined($tree);

    # окончательный этап отрисовки, шанс получают элементы имеющие в описании флаг 'post-rendering'
    $self->_post_draw($tree, $page);

    return $self->_render($tree);
}

1;
__END__

=head1 NAME
SOMI::UI::Canvas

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
