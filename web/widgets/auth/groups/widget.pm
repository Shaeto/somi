package SOMI::Widgets::Auth::Groups;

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
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::GROUPS) ) {

        # может управлять списком
        $r = $self->template('list.mt')->process($page, $self);
    }
    elsif ( $page->user->roles->canRead(SOMI::Scopes::GROUPS) ) {

        # может только читать
        $r = $self->template('list.mt')->process($page, $self);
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
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canRead(SOMI::Scopes::GROUPS) ) {

        # может только читать
        $r = $self->template('view.mt')->process($page, $self);
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

# метод отрисовки формы в режиме редактирования
sub draw_modify {
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::GROUPS) ) {

        # есть разрешение на модификацию

        $r = $self->template('edit.mt')->process($page, $self);
    }
    else {
        # нет прав на просмотр записи
        $r = $self->noaccess($page);
    }

    return $r;
}

# метод отрисовки формы в режиме создания
sub draw_add {
    my $self    = shift;
    my $page    = shift;

    my $r;

    if ( $page->user->roles->canWrite(SOMI::Scopes::GROUPS) ) {

        # есть разрешение на модификацию
        $r = $self->template('add.mt')->process($page, $self);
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

    if ( $page->user->roles->canRead(SOMI::Scopes::GROUPS) ) {
        my $group_id = $self->wparams->param('recid');

        return "<div>{=!Invalid record identifier!=}</div>" unless defined($group_id) && length($group_id);

        my ( $group, $users, $msg );
        ( $group, $msg ) = $page->config->get_record( 'groupAccessTable', $group_id );

        return "<div>{=!Can not load record:!=} $group_id</div>" unless defined($group);

        my $group_uid = $group->{'uid'};

        ( $users, $msg ) = $page->config->get_table('userAccountTable');

        my ( $group_users ) = ( [] );

        # проходим всех пользователей
        foreach my $e ( @{$users} ) {
            my $user = $e->{value};
            my $user_uid = $user->{'uid'};

            # если пользователь входит в группу - сохраняем данные
            foreach my $gm ( @{ $group->{'members'} } ) {
                if ( $gm eq $user_uid ) {
                    push @$group_users, { type => 'user', id => $user->{'name'}, enabled => $user->{'enabled'} };
                    last;
                }
            }
        }

        my $clients;
        ( $clients, $msg ) = $page->config->get_table('clientAccountTable');

        # проходим всех oauth клиентов
        foreach my $e ( @{$clients} ) {
            my $client = $e->{value};
            my $client_uid = $client->{'uid'};

            # если клиент входит в группу - сохраняем данные
            foreach my $gm ( @{ $group->{'members'} } ) {
                if ( $gm eq $client_uid ) {
                    push @$group_users, { type => 'client', id => $client->{'id'}, enabled => $client->{'enabled'} };
                    last;
                }
            }
        }

        require HTML::Entities;

        my $view_group_users;
        foreach my $gu ( sort { ($a->{type} cmp $b->{type}) || ($a->{id} cmp $b->{id}) } @$group_users ) {
            $view_group_users .= ', ' if length($view_group_users);
            my $name = ($gu->{type} eq 'client') ? '<' . $gu->{id} . '>' : $gu->{id};
            if ( $gu->{enabled} ) {
                $view_group_users .= '<b>' . HTML::Entities::encode_entities($name) . '</b>';
            }
            else {
                $view_group_users .= '<i>' . HTML::Entities::encode_entities($name) . '</i>';
            }
        }

        $view_group_users .= '&lt;none&gt;' unless length($view_group_users);

        $r = qq(<table class="table"><tbody>);
        $r .= qq(<tr><td style="width: 1%;white-space: nowrap;">{=!members of group!=}</td><td>$view_group_users</td></tr>);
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
SOMI::Widgets::Auth::Groups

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
