% use Mojo::Url;
% my ($page, $widget, $login_target) = @_;
% my $url = Mojo::URL->new( $login_target );
% $page->head(meta => { 'http-equiv' => 'refresh', content => '0; URL=<%= $url->to_string %>' });
<body>
{=!You are authorized and will be redirected to the target page in a few seconds.!=}
</body>
