<%
  use SOMI::Locale;

  my ($page, $widget) = @_;
  my $msg = SOMI::Locale::gettext 'Current security SOMI policy requires you to change your password before you can continue.';
  my @buttons = ( continue => $page->app->app_url($widget->name, [ state => 'continue' ] ), cancel => $page->app->logout_url );
%>
<style>
html,
body {
  height: 100%;
}
</style>
{{somi.widgets.app.init>}}
<body class="d-flex">
<main class="w-100 m-auto">
{{somi.widgets.control.notification><%= $page->widgets->make_wparams( [ msg => $msg, type => 'warning', @buttons ] ) %>}}
</main>
{{somi.widgets.style.colormodes>}}
</body>
