%# набор кнопок отправки данных формы
% my ($page, $widget) = @_;
% my $form_id = $widget->wparams->param('form') // 'form';
<div class="d-flex flex-nowrap align-items-center gap-2 mb-3">
% if ($widget->wparams->param('exit')) {
 <button class="btn btn-primary p-2 me-2" type="button" onclick="somi.home.goto()">{=!To Home!=}</button>
% } else {
 <button class="btn btn-primary p-2 me-2" type="button" onclick="window.history.back()">{=!Back!=}</button>
% }
% if (!$widget->wparams->param('no-reload')) {
 <button class="btn btn-outline-secondary" type="button" onclick="location.reload(true)">{=!Reload!=}</button>
% }
 <button class="btn btn-primary ms-auto" type="button" onclick="somi.stash.get('<%= $form_id %>').submit()">{=!Save!=}</button>
</div>
