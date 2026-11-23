<%
  my ($page, $widget) = @_;
  $page->head(meta => { 'http-equiv' => 'refresh', content => '10; URL=/' });
  my $loc = $page->locale_messages;
  my $title = $loc->gettext('Done');
  my $msg = $loc->gettext('You have been signed out.');
%>
<style>
html,
body {
  height: 100%;
}
</style>
<body class="d-flex">
<main class="w-100 m-auto">
{{somi.widgets.control.notification><%= $page->widgets->make_wparams( [ title => $title, msg => $msg, type => 'info', continue => $page->app->base_url ] ) %>}}
</main>
</body>
