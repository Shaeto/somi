<%
  my ($page, $widget) = @_;
  my $title = $widget->wparams->param('title') // 'Notification';
  my $msg = $widget->wparams->param('msg') // 'Message';
  my $type = $widget->wparams->param('type') // 'info';
  $type = 'info' unless $type eq 'warning' || $type eq 'danger' || $type eq 'info';
  my $continue = $widget->wparams->param('continue');
  my $cancel = $widget->wparams->param('cancel');
%>
<div id="<%= $widget->id %>" class="container">
  <div class="row">
    <div class="col-md-4"></div>
    <div class="col-md-4">
      <div class="row somi-callout somi-callout-<%= $type %>">
        <div class="col">
          <h3>{=!<%== $title %>!=}</h3>
          <p>{=!<%== $msg %>!=}</p>
% if (defined($continue)) {
          <a class="btn btn-primary" role="button" href="<%== $continue %>">{=!Continue!=}</a>
% }
% if (defined($cancel)) {
          <a class="btn btn-secondary" role="button" href="<%== $cancel %>">{=!Cancel!=}</a>
% }
        </div>
      </div>
    </div>
  </div>
</div>
