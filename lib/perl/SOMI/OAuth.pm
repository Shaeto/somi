package SOMI::OAuth;

use strict;
use warnings;

use parent 'SOMI::Base';

use SOMI::Const;
use Mojo::UserAgent;

#### Package Methods ####

#### Class Methods ####

sub new {
    my $class       = shift;
    my $credentials = shift // {};
    my $self        = $class->SUPER::new(@_);
    my $params      = shift // {};

    $self->{_credentials} = $credentials;
    $self->{_url}         = $params->{url} // SOMI::Const::WEBAPI_BASE_URL;

    return $self;
}

# создает и возвращает агента связи с бд конфигурации СОМИ
sub agent {
    my $self = shift;

    return $self->{_ua} if exists( $self->{_ua} );

    my $ua = Mojo::UserAgent->new;

    if ( exists( $self->{_credentials}->{access_token} ) ) {
        $ua->on(
            start => sub {
                my ( $ua, $tx ) = @_;
                $tx->req->headers->accept("*/*");
                $tx->req->headers->authorization( 'Bearer ' . $self->{_credentials}->{access_token} );
                if ( exists( $self->{_credentials}->{client_addr} ) ) {
                    $tx->req->headers->add( 'X-Forwarded-For' => $self->{_credentials}->{client_addr} );
                }
            }
        );
    }
    else {
        $ua->on(
            start => sub {
                my ( $ua, $tx ) = @_;
                $tx->req->headers->accept("*/*");
                $tx->req->headers->add( 'X-Forwarded-For' => $self->{_credentials}->{client_addr} );
            }
        );
    }

    $self->{_ua} = $ua;

    return $ua;
}

# получение сообщения об ошибке или из тела ответа или из его заголовков
sub _error_message {
    my $res = shift;

    my $j = $res->json;

    my $msg = '';

    return $res->message unless defined($j) && exists( $j->{error} );

    $msg = $j->{error};

    $msg .= ' [' . $j->{error_description} . ']' if exists( $j->{error_description} );

    return $msg;
}

# запрос токена доступа
sub get_access_token {
    my $self   = shift;
    my $params = shift // {};

    my $grant_type = $params->{grant_type};

    return ( undef, 'unsupported_grant_type' ) unless defined($grant_type) && length($grant_type);

    if ( $grant_type eq 'password' ) {
        my $url       = $self->{_url} . SOMI::Const::WEBAPI_OAUTH_TOKEN_URI;
        my $username  = $params->{username};
        my $password  = $params->{password};
        my $client_id = $params->{client_id} // $self->{_credentials}->{client_id};

        my $form = { grant_type => $grant_type, username => $username, password => $password };

        $form->{client_id} = $client_id if defined($client_id) && length($client_id);

        my $r = $self->agent->post( $url => form => $form );

        my $res = $r->result;

        return ( undef, _error_message($res) ) unless $res->is_success;

        my $j = $res->json;

        return ( undef, 'invalid_token' ) unless defined($j) && exists( $j->{access_token} );

        return ( $j, 'OK' );
    }

    return ( undef, 'unsupported_grant_type' );
}

# запрос информации о данном пользователе
sub get_userinfo {
    my $self   = shift;
    my $params = shift // {};

    my $url = $self->{_url} . SOMI::Const::WEBAPI_OPENID_USERINFO_URI;

    my $r = $self->agent->get($url);

    my $res = $r->result;

    return ( undef, _error_message($res) ) unless $res->is_success;

    my $j = $res->json;

    return ( undef, 'invalid response' ) unless defined($j) && exists( $j->{sub} );

    return ( $j, 'OK' );
}

1;
