% my ($page, $widget) = @_;
% my $form_id = $widget->wparams->param('form') // 'form';
<div class="d-flex mb-3">
  <button class="btn btn-primary p-2 me-2" type="button" onclick="window.history.back()">{=!Back!=}</button>
  <button class="btn btn-secondary me-auto p-2" type="button" onclick="location.reload(true)">{=!Reload!=}</button>
  <button class="btn btn-primary p-2 me-2" type="button" onclick="somi.stash.get('<%= $form_id %>').submit()">{=!Save!=}</button>
</div>
