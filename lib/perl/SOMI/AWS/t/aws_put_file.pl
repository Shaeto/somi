#!/usr/bin/perl

use strict;
use warnings;

use v5.24;

use Data::Dumper;

use Data::UUID;

use POSIX qw(strftime);

use Mojo::UserAgent;
use Mojo::Util qw(b64_encode url_escape url_unescape);
use Mojo::JSON qw(decode_json encode_json);

use Crypt::Mac::HMAC;
use Crypt::Digest::SHA256;
use Crypt::JWT qw(decode_jwt encode_jwt);

use lib '../../..';

use SOMI::AWS::SignatureV4;

my $access_key_id     = 'ACCESS-KEY-ID';
my $access_secret_key = 'ACCESS-SECRET-KEY';

# set if we use sts temporary credentials
my $session_token = '';

my $service   = 's3';
my $region    = "us-east-1";
my $bucket_id = 'somi-bucket1';

my $bucket_url = "https://$service.$region.amazonaws.com/$bucket_id";

say "region is [$region]";
say "bucket url is $bucket_url";

my $aws_sign = SOMI::AWS::SignatureV4->new( $region, $service, $access_key_id, $access_secret_key, $session_token );

my $ua = Mojo::UserAgent->new;

# AWS Signature Version 4
$ua->on(
    start => sub {
        my ( $ua, $tx ) = @_;

        my $authorization = $aws_sign->calculate( $tx->req->fix_headers->method, $tx->req->url, $tx->req->headers );

        if ( length($authorization) ) {
            $tx->req->headers->authorization($authorization);
        }
    }
);

my $url = "$bucket_url/test_file";

my $payload = 'Hello World!';

# a signle chunk PUT (https://docs.aws.amazon.com/AmazonS3/latest/API/sig-v4-header-based-auth.html)

my $now = time();

my $tx = $ua->put(
    $url => {
        'x-amz-content-sha256' => Crypt::Digest::SHA256::sha256_hex($payload),
        'x-amz-date'           => strftime( '%Y%m%dT%H%M%SZ', gmtime($now) )
    } => $payload
);

say Dumper ($tx);
