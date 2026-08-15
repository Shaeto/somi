package SOMI::Message::Request;

use Mojo::Base 'Mojo::Message::Request';

use List::Util qw(any);
use Mojo::Util qw(network_contains);

has [qw(original_remote_address)];

#### Class Methods ####

sub new {
  my $self = shift->SUPER::new(@_);
}

sub cgi {
  my $self = shift;

  $self->parse(\%ENV);

  $self->remote_address($ENV{REMOTE_ADDR});

  binmode STDIN;
  my $len = $self->headers->content_length;
  until ($self->is_finished) {
    my $chunk = ($len && $len < 131072) ? $len : 131072;
    last unless my $read = STDIN->read(my $buffer, $chunk, 0);
    $self->parse($buffer);
    last if ($len -= $read) <= 0;
  }

  return $self;
}

sub cookie {
  my $self = shift;
  my $name = shift;

  for (@{$self->cookies}) {
    return $_->value if $_->name eq $name;
  }
}

sub remote_address {
  my $self = shift;

  return $self->original_remote_address(@_) if @_;
  return $self->original_remote_address unless $self->reverse_proxy;

  # Reverse proxy
  my @addrs   = split /\s*,\s*/, ($self->headers->header('X-Forwarded-For') // '');
  my $trusted = $self->trusted_proxies;
  return @addrs ? $addrs[-1] : $self->original_remote_address unless @$trusted;

  push @addrs, $self->original_remote_address;
  for my $addr (reverse @addrs) {
    return $addr unless any { network_contains($_, $addr) } @$trusted;
  }
  return $addrs[0];
}

1;
__END__

=head1 NAME
SOMI::Message::Request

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
