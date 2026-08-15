<%
  my ($page, $widget, $list) = @_;
  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $selected = $widget->wparams->param('selected');
  my $input_attributes = '';
  if ($widget->readonly) {
    $input_attributes .= ' disabled';
  }
  if ($widget->wparams->param('required')) {
    $input_attributes .= ' required';
  }
%>
<select class="form-select" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $input_attributes %>>
% if (defined($selected)) {
%   for(my $i = 0; $i < @$list; $i += 2) {
<option value="<%== $list->[$i] %>"<%= ($selected eq $list->[$i]) ? ' selected' : '' %>><%== $list->[$i+1] %></option>
%   }
% } else {
%   for(my $i = 0; $i < @$list; $i += 2) {
<option value="<%== $list->[$i] %>"><%== $list->[$i+1] %></option>
%   }
% }
</select>
