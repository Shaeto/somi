use Test::More tests => 5;

BEGIN { use_ok('SOMI::AWS::SignatureV4'); use_ok('Mojo::Headers'); use_ok('Mojo::URL'); };

my $service   = 's3';
my $region    = "us-east-1";
my $bucket_id = 'somi-bucket1';

my $access_key_id     = 'ACCESS-KEY-ID';
my $access_secret_key = 'ACCESS-SECRET-KEY';

my $aws_sign = SOMI::AWS::SignatureV4->new($region, $service, $access_key_id, $access_secret_key);
ok($aws_sign);

my $authorization = $aws_sign->calculate('GET', Mojo::URL->new("https://$service.$region.amazonaws.com/$bucket_id"), Mojo::Headers->new->add('x-amz-date' => '00000000T000000Z'));
ok($authorization eq 'AWS4-HMAC-SHA256 Credential=ACCESS-KEY-ID/00000000/us-east-1/s3/aws4_request,SignedHeaders=x-amz-content-sha256;x-amz-date,Signature=a30c0232dab10087d6f295320359616ae6c6feef01c5bf302d25224a7e29eff0');
