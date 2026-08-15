% my ($page, $widget) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $readonly = $widget->readonly ? ' disabled' : '';
<textarea class="form-control" rows="20" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $readonly %>>
</textarea>
