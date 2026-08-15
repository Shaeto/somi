package SOMI::Address;

use strict;
use warnings;

#### Class Methods ####

sub new {
    my $class = shift;
    my $url   = shift;

    my $self = { _url => $url };

    if ( $url =~ /^(\w+|\*)\:\/\/((?:[\w\-_\.]+|\*)(?:\:\d+|\:\*)?)(|\/.*)$/ ) {
        $self->{_scheme} = $1;

        my $hp   = $2;
        my $path = $3;

        if ( $hp =~ /([\w\-_\.]+|\*)\:(\d+|\*)/ ) {
            $self->{_host} = $1;
            $self->{_port} = $2;
        }
        else {
            $self->{_host} = $hp;
        }

        if ( length($path) ) {
            $self->{_path} = substr $path, 1;
        }
    }

    bless $self, $class;
    return $self;
}

sub scheme {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_scheme} = $value;
        return $self;
    }

    return $self->{_scheme} || '';
}

sub host {
    my $self  = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_host} = $value;
        return $self;
    }

    return $self->{_host} || '';
}

sub port {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_port} = $value;
        return $self;
    }

    return $self->{_port} || '';
}

sub path {
    my $self = shift;
    my $value = shift;

    if (defined($value)) {
        $self->{_path} = $value;
        return $self;
    }

    return $self->{_path} || '';
}

sub url {
    my $self = shift;

    return $self->{_url} if ( !exists( $self->{_scheme} ) );

    my $url_ = $self->scheme . '://';

    $url_ .= $self->host;

    my $port_ = $self->port;
    $url_ .= ':' . $port_ if length($port_);

    my $path_ = $self->path;
    $url_ .= '/' . $path_ if length($path_);

    return $url_;
}

sub secure {
    my $self = shift;

    my $s = $self->scheme;

    return 1 if 'https' eq $s;

    return 0;
}

1;
__END__

=head1 NAME
SOMI::Address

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
