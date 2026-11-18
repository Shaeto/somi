package SOMI::Widgets::Logs;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Roles;
use SOMI::Scopes;
use SOMI::Utils::DateTime;

use DateTime::TimeZone;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки элемента
sub draw {
    my $self = shift;
    my $page = shift;

    return $self->template('viewer.mt')->process( $page, $self );
}

# отображение списка логов
sub draw_list {
    my $self = shift;
    my $page = shift;

    return $self->template('list.mt')->process( $page, $self );
}

# получение списка логов и их свойства
sub call_list {
    my $self    = shift;
    my $app     = shift;
    my $req     = shift;
    my $res     = shift;
    my $session = shift;
    my $user    = shift;

    if ( !defined($user) || !$user->roles->canRead(SOMI::Scopes::LOG) ) {
        return ( 403, json => [] );
    }

    if ( $req->method eq 'GET' ) {
        require SOMI::Logs::History;

        my $modules = SOMI::Logs::History->new->modules;

        return ( 200, json => $modules );
    }

    return ( 403, json => [] );
}

# отображение результата выборки по журналам
sub draw_history {
    my $self = shift;
    my $page = shift;

    return $self->template('history.mt')->process( $page, $self );
}

# запрос выборки по журналам и получение результата
sub call_history {
    my $self    = shift;
    my $app     = shift;
    my $req     = shift;
    my $res     = shift;
    my $session = shift;
    my $user    = shift;

    if ( !defined($user) || !$user->roles->canRead(SOMI::Scopes::LOG) ) {
        return ( 403, json => [] );
    }

    if ( $req->method eq 'GET' ) {
        my ($search_params, $error_msg) = $self->_parse_common_params($req);

        return ( 400, json => { error => { message => $error_msg } } ) if !defined($search_params);

        require JSON;
        $self->log->audit('user: \'' . $session->username . '\' host: \'' . $session->remote_address . '\' requested logs: ' . JSON->new->utf8(0)->encode($search_params));

        require SOMI::Logs::History;
        my $dlh = SOMI::Logs::History->new($search_params);
        my $messages = $dlh->messages();

        $self->_set_common_fields( $dlh, $messages);

        return ( 200, json => $messages );
    }

    return ( 403, json => [] );
}

sub _set_common_fields {
    my $self = shift;
    my $dlh  = shift;
    my $res  = shift;    # reference to output hash

    my $params = $dlh->params;

    $res->{timezone} = SOMI::Utils::DateTime::timezone;
    $res->{tz} = DateTime::TimeZone->new( name => 'local' )->name;
    $res->{limit}    = $params->{limit} if exists( $params->{limit} );
    $res->{debug}    = $params->{debug} if exists( $params->{debug} );
    $res->{start_time} = $params->{start_time} if exists( $params->{start_time} );
    $res->{end_time} = $params->{end_time} if exists( $params->{end_time} );

    return $res;
}

sub _parse_common_params {
    my $self = shift;
    my $req  = shift;

    my $res = {};

    my $cid = $req->param('cid');
    if ( defined($cid) && length($cid) ) {
        $res->{cid} = $cid;
    }

    my $dir = $req->param('dir');
    if ( defined($dir) && length($dir) ) {
        $res->{dir} = $dir;
    }

    my $lvl = $req->param('lvl');
    if ( defined($lvl) && length($lvl) ) {
        $res->{lvl} = uc $lvl;
    }

    my $start_time = $req->param('start_time');
    if ( defined($start_time) && length($start_time) ) {
        if ( $start_time =~ /^\d*$/ ) {
            $res->{start_time} = $start_time;
        }
        else {
            my $t = SOMI::Utils::DateTime::parse_datetime_iso8601_ms(uc $start_time);
            if ( defined($t) ) {
                $res->{start_time} = $t;
            }
            else {
                return ( undef, "failed to parse start time parameter: $start_time" );
            }
        }
    }

    my $end_time = $req->param('end_time');
    if ( defined($end_time) && length($end_time) ) {
        if ( $end_time =~ /^\d*$/ ) {
            $res->{end_time} = $end_time;
        }
        else {
            my $t = SOMI::Utils::DateTime::parse_datetime_iso8601_ms(uc $end_time);
            if ( defined($t) ) {
                $res->{end_time} = $t;
            }
            else {
                return ( undef, "failed to parse end time parameter: $end_time" );
            }
        }
    }

    my $text = $req->param('text');
    if ( defined($text) && length($text) ) {
        if ($text =~ /cid\:\s*(\d+)/i) {
            $res->{cid} = $1;
            $text =~ s/cid:\s*\d+//gi;
        }
        $text =~ s/^\s+//g;
        $text =~ s/\s+$//g;
        $res->{text} = $text if length($text);
    }

    my $direction = $req->param('direction');
    if ( defined($direction) && length($direction) ) {
        $res->{direction} = $direction;
    }

    if ((lc ($req->param('string_time') || '0') eq 'true') || (($req->param('string_time') || '0') eq '1')) {
        $res->{str_time} = 1;
    }

    my $module = $req->param('module');
    if ( defined($module) && length($module) ) {
        $res->{module} = $module;
    }

    my $zone = $req->param('zone') || $req->param('zones');
    if ( defined($zone) && length($zone) ) {
        $res->{zone} = $zone;
    }

    my $limit = $req->param('limit');
    if ( defined($limit) && length($limit) && $limit < 10000) {
        $res->{limit} = $limit;
    }
    else {
        $res->{limit} = 1000;
    }

    return ($res, undef);
}

1;
__END__

=head1 NAME
SOMI::Widgets::Logs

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
