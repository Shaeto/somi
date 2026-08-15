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
