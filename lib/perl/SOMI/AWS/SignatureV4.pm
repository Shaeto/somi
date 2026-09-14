package SOMI::AWS::SignatureV4;

use strict;
use warnings;

use POSIX qw(strftime);

use Mojo::Util qw(b64_encode url_escape url_unescape);

use Crypt::Mac::HMAC;
use Crypt::Digest::SHA256;

#### Class Methods ####

sub new {
    my $class   = shift;
    my $region  = shift;
    my $service = shift;

    my $access_key_id     = shift;
    my $access_secret_key = shift;
    my $session_token     = shift;

    my $self = {
        _current_signature => '',
        _region            => $region,
        _service           => $service,
        _access_key_id     => $access_key_id,
        _access_secret_key => $access_secret_key,
        _session_token     => $session_token,
        _datetime          => '00000000T000000Z'
    };

    my $now = time();
    $self->{_datetime} = strftime( '%Y%m%dT%H%M%SZ', gmtime($now) );

    bless $self, $class;
    return $self;
}

sub region {
    my $self = shift;

    return $self->{_region};
}

sub service {
    my $self = shift;

    return $self->{_service};
}

sub access_key_id {
    my $self = shift;

    return $self->{_access_key_id};
}

sub access_secret_key {
    my $self = shift;

    return $self->{_access_secret_key};
}

sub session_token {
    my $self = shift;

    return $self->{_session_token};
}

sub current_signature {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_current_signature} = $value;
        return $self;
    }

    return $self->{_current_signature};
}

sub datetime {
    my $self  = shift;
    my $value = shift;

    if ( defined($value) ) {
        $self->{_datetime} = $value;
        return $self;
    }

    return $self->{_datetime};
}

sub date {
    my $self = shift;

    return substr( $self->{_datetime}, 0, 8 );
}

sub calculate {
    my $self = shift;

    # HTTP method (GET, PUT, ...)
    my $method = shift;

    # Mojo::URL
    my $url = shift;

    # Mojo::Headers
    my $headers = shift;

    my ( $_credential, $_signed_headers, $_signature ) = ( '', '', '' );

    # force existing of the x-amz-date
    if ( !$headers->header('x-amz-date') ) {
        $headers->add( 'x-amz-date', $self->datetime );
    }

    my $_hashed_payload;

    # HashedPayload
    {
        # The x-amz-content-sha256 header is required for all AWS Signature Version 4 requests.
        # It provides a hash of the request payload. If there is no payload, you must provide the hash of an empty string.

        # try to take this value from header
        $_hashed_payload = $headers->header('x-amz-content-sha256');

        if ( !defined($_hashed_payload) || length($_hashed_payload) == 0 ) {
            $_hashed_payload = Crypt::Digest::SHA256::sha256_hex('');
            $headers->add( 'x-amz-content-sha256', $_hashed_payload );
        }
    }

    my $_canonical_request;

    # HTTPMethod
    $_canonical_request = $method;
    $_canonical_request .= "\n";

    # CanonicalURI
    $_canonical_request .= $url->path->to_string;
    $_canonical_request .= "\n";

    # CanonicalQueryString
    {
        my @a;
        foreach my $name ( @{ $url->query->names } ) {
            foreach my $val ( @{ $url->query->every_param($name) } ) {
                push @a, url_escape( $name, '^A-Za-z0-9\-._~' ) . '=' . url_escape( $val, '^A-Za-z0-9\-._~' );
            }
        }
        @a = sort @a;
        for ( my $i = 0 ; $i <= $#a ; $i++ ) {
            $_canonical_request .= '&' if $i;
            $_canonical_request .= $a[$i];
        }
    }
    $_canonical_request .= "\n";

    # CanonicalHeaders
    {
        my @a;
        foreach my $name ( @{ $headers->names } ) {
            foreach my $val ( @{ $headers->every_header($name) } ) {
                push @a, url_escape( lc($name), '^A-Za-z0-9\-._~' ) . ':' . Mojo::Util::trim($val);
            }
        }
        @a = sort @a;
        for ( my $i = 0 ; $i <= $#a ; $i++ ) {
            $_canonical_request .= "\n" if $i;
            $_canonical_request .= $a[$i];
        }

        # end of headers
        $_canonical_request .= "\n";
    }
    $_canonical_request .= "\n";

    # SignedHeaders
    {
        my @a = sort { lc($a) cmp lc($b) } @{ $headers->names };

        for ( my $i = 0 ; $i <= $#a ; $i++ ) {
            $_signed_headers .= ';' if $i;
            $_signed_headers .= lc( $a[$i] );
        }
        $_canonical_request .= $_signed_headers;
    }
    $_canonical_request .= "\n";

    # HashedPayload
    $_canonical_request .= $_hashed_payload;

    # generate (or may be ask from headers) request date and date/time
    {
        my $_datetime = $headers->header('x-amz-date');

        if ( !defined($_datetime) ) {
            my $now = time();
            $self->datetime( strftime( '%Y%m%dT%H%M%SZ', gmtime($now) ) );
        }
        else {
            $self->datetime($_datetime);
        }
    }

    # Signature
    {
        # String to Sign
        my $_string_to_sign = 'AWS4-HMAC-SHA256';
        $_string_to_sign .= "\n";

        $_string_to_sign .= $self->datetime;
        $_string_to_sign .= "\n";

        $_string_to_sign .= $self->date . '/' . $self->region . '/' . $self->service . '/aws4_request';
        $_string_to_sign .= "\n";
        $_string_to_sign .= Crypt::Digest::SHA256::sha256_hex($_canonical_request);

        my $DateKey              = Crypt::Mac::HMAC::hmac( 'SHA256', 'AWS4' . $self->access_secret_key, $self->date );
        my $DateRegionKey        = Crypt::Mac::HMAC::hmac( 'SHA256', $DateKey,                          $self->region );
        my $DateRegionServiceKey = Crypt::Mac::HMAC::hmac( 'SHA256', $DateRegionKey,                    $self->service );
        my $SigningKey           = Crypt::Mac::HMAC::hmac( 'SHA256', $DateRegionServiceKey,             'aws4_request' );

        $_signature = Crypt::Mac::HMAC::hmac_hex( 'SHA256', $SigningKey, $_string_to_sign );
    }

    # Credential
    $_credential = $self->access_key_id . '/' . $self->date . '/' . $self->region . '/' . $self->service . '/aws4_request';

    $self->current_signature($_signature);

    return "AWS4-HMAC-SHA256 Credential=$_credential,SignedHeaders=$_signed_headers,Signature=$_signature";
}

sub chunk {
    my $self = shift;

    my $chunk = shift;

    # Signature
    my $_signature;

    {
        # String to Sign
        my $_string_to_sign = 'AWS4-HMAC-SHA256-PAYLOAD';
        $_string_to_sign .= "\n";

        $_string_to_sign .= $self->datetime;
        $_string_to_sign .= "\n";

        $_string_to_sign .= $self->date . '/' . $self->region . '/' . $self->service . '/aws4_request';
        $_string_to_sign .= "\n";

        $_string_to_sign .= $self->current_signature;
        $_string_to_sign .= "\n";

        $_string_to_sign .= Crypt::Digest::SHA256::sha256_hex('');
        $_string_to_sign .= "\n";

        $_string_to_sign .= Crypt::Digest::SHA256::sha256_hex($chunk);

        my $DateKey              = Crypt::Mac::HMAC::hmac( 'SHA256', 'AWS4' . $self->access_secret_key, $self->date );
        my $DateRegionKey        = Crypt::Mac::HMAC::hmac( 'SHA256', $DateKey,                          $self->region );
        my $DateRegionServiceKey = Crypt::Mac::HMAC::hmac( 'SHA256', $DateRegionKey,                    $self->service );
        my $SigningKey           = Crypt::Mac::HMAC::hmac( 'SHA256', $DateRegionServiceKey,             'aws4_request' );

        $_signature = Crypt::Mac::HMAC::hmac_hex( 'SHA256', $SigningKey, $_string_to_sign );
    }

    $self->current_signature($_signature);

    return $_signature;
}

1;

__END__

=head1 NAME
SOMI::AWS::SignatureV4 - is a standalone library for generating authorization headers and signatures according to the specifications of the AWS Signature Version 4 signing process

=head1 REFERENCE
Authenticating Requests (AWS Signature Version 4) - L<https://docs.aws.amazon.com/AmazonS3/latest/API/sig-v4-authenticating-requests.html>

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

=head1 SYNOPSIS

use SOMI::AWS::SignatureV4;

my $access_key_id     = 'ACCESS-KEY-ID';
my $access_secret_key = 'ACCESS-SECRET-KEY';

# set if we use sts temporary credentials
my $session_token = '';

my $service   = 's3';
my $region    = "us-east-1";
my $bucket_id = 'somi-bucket1';

my $bucket_url = "https://$service.$region.amazonaws.com/$bucket_id";

my $aws_sign = SOMI::AWS::SignatureV4->new($region, $service, $access_key_id, $access_secret_key, $session_token);

my $ua = Mojo::UserAgent->new;

# set callback for generation AWS Signature Version 4
$ua->on(
    start => sub {
        my ( $ua, $tx ) = @_;

        my $authorization = $aws_sign->calculate($tx->req->fix_headers->method, $tx->req->url, $tx->req->headers);

        if (length($authorization)) {
            $tx->req->headers->authorization($authorization);
        }
    }
);

my $url = "$bucket_url/test_file";

my $params = { };

if ($session_token) {
    $params->{ 'x-amz-security-token' } = $session_token;
}

my $tx = $ua->get(
    $url => $params
);

=cut
