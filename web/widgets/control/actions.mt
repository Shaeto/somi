% my ($page, $widget, $list) = @_;
% my $ctrl_label = $widget->wparams->param('label') // '';
% my $ctrl_id = $widget->id;
% my $readonly = $widget->readonly ? ' disabled' : '';
% if ($widget->readonly) {
<pre style="white-space: pre-wrap;">
<div class="form-control" <%= $widget->html_attrs %>>
</div>
</pre>
% } else {
<textarea class="form-control" rows="10" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $readonly %>>
</textarea>
% }
