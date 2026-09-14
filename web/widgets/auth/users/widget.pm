package SOMI::Widgets::Auth::Users;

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

    if ( $page->user->roles->canWrite(SOMI::Scopes::USERS) ) {

        # может управлять списком
        $r = $self->template('list.mt')->process( $page, $self );
    }
    elsif ( $page->user->roles->canRead(SOMI::Scopes::USERS) ) {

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

    $has_access = 1 if $page->user->roles->canRead(SOMI::Scopes::USERS);

    if ( !$has_access ) {
        my $recid = $self->wparams->param('recid');
        if ( defined($recid) && length($recid) ) {
            $has_access = $page->user->roles->canRead(SOMI::Scopes::USERS . ":$recid");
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

    $has_access = 1 if $page->user->roles->canWrite(SOMI::Scopes::USERS);

    if ( !$has_access ) {
        my $recid = $self->wparams->param('recid');
        if ( defined($recid) && length($recid) ) {
            $has_access = $page->user->roles->canWrite(SOMI::Scopes::USERS . ":$recid");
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

    if ( $page->user->roles->canWrite(SOMI::Scopes::USERS) ) {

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

    if ( $page->user->roles->canRead(SOMI::Scopes::USERS) ) {
        my $user_id = $self->wparams->param('recid');

        return "<div>{=!Invalid record identifier!=}</div>" unless defined($user_id) && length($user_id);

        my ( $user, $groups, $msg );
        ( $user, $msg ) = $page->config->get_record( 'userAccountTable', $user_id );

        return "<div>{=!Can not load record:!=} $user_id</div>" unless defined($user);

        my $user_uid = $user->{'uid'};

        ( $groups, $msg ) = $page->config->get_table('groupAccessTable');

        my ( $user_groups, $user_roles ) = ( [], [] );

        # проходим все группы
        foreach my $e ( @{$groups} ) {
            my $group = $e->{value};

            # если пользователь входит в группу - сохраняем данные
            foreach my $gm ( @{ $group->{'members'} } ) {
                if ( $gm eq $user_uid ) {
                    push @$user_groups, { name => $group->{'name'}, enabled => $group->{'enabled'} };
                    push @$user_roles, @{ $group->{'roles'} } if $group->{'enabled'};
                    last;
                }
            }
        }

        require HTML::Entities;

        my $view_user_groups;
        foreach my $ug ( sort { $a->{name} cmp $b->{name} } @$user_groups ) {
            $view_user_groups .= ', ' if length($view_user_groups);
            if ( $ug->{enabled} ) {
                $view_user_groups .= '<b>' . HTML::Entities::encode_entities($ug->{name}) . '</b>';
            }
            else {
                $view_user_groups .= '<i>' . HTML::Entities::encode_entities($ug->{name}) . '</i>';
            }
        }

        $view_user_groups .= '&lt;none&gt;' unless length($view_user_groups);

        my $view_user_permissions;
        foreach my $ur (@$user_roles) {
            $view_user_permissions .= ', ' if length($view_user_permissions);
            $view_user_permissions .= $ur;
        }

        $view_user_permissions .= '&lt;none&gt;' unless length($view_user_permissions);

        $r = qq(<table class="table"><tbody>);
        $r .= qq(<tr><td style="width: 1%;white-space: nowrap;">{=!member of groups!=}</td><td>$view_user_groups</td></tr>);
        $r .= qq(<tr><td style="width: 1%;white-space: nowrap;">{=!permissions!=}</td><td>$view_user_permissions</td></tr>);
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
SOMI::Widgets::Auth::Users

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
