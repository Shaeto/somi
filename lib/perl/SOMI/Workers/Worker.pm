package SOMI::Workers::Worker;

use strict;
use warnings;

use parent 'SOMI::Base';

use SOMI::Const;
use SOMI::Utils::Stash;

#### Class Methods ####

sub new {
    my $class  = shift;
    my $uid    = shift;

    return undef unless defined $uid;

    my $self = $class->SUPER::new(@_);

    my $params = shift // {};

    my $stash_path = exists( $params->{stash_path} ) ? $params->{stash_path} : SOMI::Const::STASH_PATH;
    my $stash_file_path = "$stash_path/$uid.json";

    my %cfg;

    tie %cfg, 'SOMI::Utils::Stash', $stash_file_path;

    my $stash = \%cfg;

    $self->{ _uid } = $uid;
    $self->{ _params } = $params;
    $self->{ _stash } = $stash;

    return $self;
}

sub DESTROY {

    # destructor
    my $self = shift;

    untie %{ $self->{_stash} };
}

sub params {
    my $self = shift;

    return $self->{_params};
}

# access to worker persistent store
sub stash {
    my $self = shift;

    return $self->{_stash};
}

# get worker uid
sub uid {
    my $self = shift;

    return $self->{_uid};
}

# recommended way to get or set worker execution status
# return pair (current status message, current status code)
# $self->status() returns "current status"
# $self->status($message, $code) sets "current status"
sub status {
    my $self = shift;
    my $msg  = shift;
    my $code = shift;

    if ( defined $msg ) {
        $code = '' unless defined $code;

        $self->stash->{last_status_msg}  = $msg;
        $self->stash->{last_status_code} = $code;

        $self->log->info( $self->uid . " set new status to ($msg, $code)" );
        return $self;
    }

    $msg  = $self->stash->{last_status_msg}  if exists $self->stash->{last_status_msg};
    $code = $self->stash->{last_status_code} if exists $self->stash->{last_status_code};

    $msg  = '' unless defined $msg;
    $code = '' unless defined $code;

    return ( $msg, $code );
}

sub run {
    my $self = shift;
    my $man  = shift;

    $self->log->error('Huh?');

    return $self;
}

1;

__END__

=head1 NAME
SOMI::Workers::Worker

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
