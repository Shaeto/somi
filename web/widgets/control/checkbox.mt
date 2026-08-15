% my ($page, $widget, $list) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $readonly = $widget->readonly ? ' disabled' : '';
<input class="form-check-input" type="checkbox" value=1 <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $readonly %>>
