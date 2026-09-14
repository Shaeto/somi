package SOMI::Widgets::Auth::Clients;

use strict;
use warnings;

use parent 'SOMI::Widgets::Widget';

use SOMI::Scopes;

### методы класса

sub new {
    return shift->SUPER::new(@_);
}

# метод отрисовки таблицы записей
sub draw_list {
    my $self = shift;
    my $page = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::CLIENTS) ) {

        # может управлять списком
        $r = $self->template('list.mt')->process( $page, $self );
    }
    elsif ( $page->user->roles->canRead(SOMI::Scopes::CLIENTS) ) {

        # может только читать
        $r = $self->template('list.mt')->process( $page, $self );
    }
    else {
        # нет прав на данные
        $r = $self->noaccess($page);

        # TODO: вообще такого не должно происходить и тут нужно бы позаботиться о аудите
    }

    return $r;
}

# метод отрисовки формы в режиме просмотра
sub draw_view {
    my $self = shift;
    my $page = shift;

    my $r;

    my $has_access;

    $has_access = 1 if $page->user->roles->canRead(SOMI::Scopes::CLIENTS);

    if ( !$has_access ) {
        my $recid = $self->wparams->param('recid');
        if ( defined($recid) && length($recid) ) {
            $has_access = $page->user->roles->canRead(SOMI::Scopes::CLIENTS . ":$recid");
        }
    }

    if ($has_access) {

        # может только читать
        $r = $self->template('view.mt')->process( $page, $self );
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

# метод отрисовки формы в режиме редактирования
sub draw_modify {
    my $self = shift;
    my $page = shift;

    my $r;

    my $has_access;

    $has_access = 1 if $page->user->roles->canWrite(SOMI::Scopes::CLIENTS);

    if ( !$has_access ) {
        my $recid = $self->wparams->param('recid');
        if ( defined($recid) && length($recid) ) {
            $has_access = $page->user->roles->canWrite(SOMI::Scopes::CLIENTS . ":$recid");
        }
    }

    if ($has_access) {

        # есть разрешение на модификацию

        $r = $self->template('edit.mt')->process( $page, $self );
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

# метод отрисовки формы в режиме создания
sub draw_add {
    my $self = shift;
    my $page = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::CLIENTS) ) {

        # есть разрешение на модификацию
        $r = $self->template('add.mt')->process( $page, $self );
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

# метод отрисовки деталей записи

sub draw_details {
    my $self = shift;
    my $page = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::CLIENTS) ) {
        my $client_id = $self->wparams->param('recid');

        return "<div>{=!Invalid record identifier!=}</div>" unless defined($client_id) && length($client_id);

        my ( $client, $groups, $msg );
        ( $client, $msg ) = $page->config->get_record( 'clientAccountTable', $client_id );

        return "<div>{=!Can not load record:!=} $client_id</div>" unless defined($client);

        my $client_uid = $client->{'uid'};

        ( $groups, $msg ) = $page->config->get_table('groupAccessTable');

        my ( $client_groups, $client_roles ) = ( [], [] );

        # проходим все группы
        foreach my $e ( @{$groups} ) {
            my $group = $e->{value};

            # если пользователь входит в группу - сохраняем данные
            foreach my $gm ( @{ $group->{'members'} } ) {
                if ( $gm eq $client_uid ) {
                    push @$client_groups, { name => $group->{'name'}, enabled => $group->{'enabled'} };
                    push @$client_roles, @{ $group->{'roles'} } if $group->{'enabled'};
                    last;
                }
            }
        }

        require HTML::Entities;

        my $view_client_groups;
        foreach my $ug ( sort { $a->{name} cmp $b->{name} } @$client_groups ) {
            $view_client_groups .= ', ' if length($view_client_groups);
            if ( $ug->{enabled} ) {
                $view_client_groups .= '<b>' . HTML::Entities::encode_entities($ug->{name}) . '</b>';
            }
            else {
                $view_client_groups .= '<i>' . HTML::Entities::encode_entities($ug->{name}) . '</i>';
            }
        }

        $view_client_groups .= '&lt;none&gt;' unless length($view_client_groups);

        my $view_client_permissions;
        foreach my $ur (@$client_roles) {
            $view_client_permissions .= ', ' if length($view_client_permissions);
            $view_client_permissions .= $ur;
        }

        $view_client_permissions .= '&lt;none&gt;' unless length($view_client_permissions);

        $r = qq(<table class="table"><tbody>);
        $r .= qq(<tr><td style="width: 1%;white-space: nowrap;">{=!member of groups!=}</td><td>$view_client_groups</td></tr>);
        $r .= qq(<tr><td style="width: 1%;white-space: nowrap;">{=!permissions!=}</td><td>$view_client_permissions</td></tr>);
        $r .= qq(</tbody></table>);
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

1;
__END__

=head1 NAME
SOMI::Widgets::Auth::Clients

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
