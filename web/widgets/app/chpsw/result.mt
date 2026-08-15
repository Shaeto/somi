<%
  my ($page, $widget) = @_;
  my $title = 'The password was successfully changed';
  my $msg = 'To continue working, you must log in to the system with a new password.';
  my @buttons = ( continue => $page->app->logout_url );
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
{{somi.widgets.control.notification><%= $page->widgets->make_wparams( [ title => $title, msg => $msg, type => 'info', @buttons ] ) %>}}
</main>
{{somi.widgets.style.colormodes>}}
</body>
