% my ($page, $widget) = @_;
% my $recid = $widget->wparams->param('recid');
% my $table_id = $widget->wparams->param('table_id');
% my $can_edit = $widget->wparams->param('can_edit');
<div class="d-flex mb-3">
  <button class="btn btn-primary p-2 me-2" type="button" onclick="window.history.back()">{=!Back!=}</button>
  <button class="btn btn-secondary p-2 me-2" type="button" onclick="somi.home.goto('somi.widgets.config.<%= $table_id %>.view', { recid: '<%= $recid %>'})">{=!Reload!=}</button>
% if ($can_edit) {
  <button class="ms-auto p-2 btn btn-secondary" type="button" onclick="somi.home.goto('somi.widgets.config.<%= $table_id %>.modify', { recid: '<%= $recid %>'})">{=!Switch to edit mode!=}</button>
% }
</div>
