package SOMI::Workers::Alert;

use strict;
use warnings;

use parent 'SOMI::Workers::Worker';

use MIME::Lite;

#### Class Methods ####

sub new { shift->SUPER::new(@_) }

sub notify {
    my $self         = shift;
    my $subject      = shift;
    my $notification = shift;

    # optional parameter
    my $mailto = shift;

    # check if notification is enabled
    return 1 unless $self->params->{mail}->{value};

    $mailto = $self->params->{mailto}->{value} if ( !defined($mailto) || !length($mailto) ) && exists $self->params->{mailto};

    return 0 unless defined $mailto && length $mailto;

    $notification = $self->params->{notification}->{value}
      if ( !defined($notification) || !length($notification) ) && exists $self->params->{notification}->{value};

    if ($@) {
        $self->log->error( 'Failed to load Email modules' . $@ );

        return 0;
    }

    my $email = MIME::Lite->new(
        To      => $mailto,
        From    => 'alerts@novoscript.ru',
        Type    => 'text/html',
        Subject => $subject,
        Data    => $notification,
    );

    $email->send();

    if ( $email->last_send_successful() ) {
        $self->log->warn( "Sent notification \"$subject\" from " . $self->uid . " to $mailto" );
    }
    else {
        $self->log->error( "Failed to send notification \"$subject\" from " . $self->uid . " to $mailto" );
    }

    return $email->last_send_successful();
}

sub run {
    my $self   = shift;
    my $man    = shift;
    my $params = shift;

    return $self;
}

1;

__END__

=head1 NAME
SOMI::Workers::Alert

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
