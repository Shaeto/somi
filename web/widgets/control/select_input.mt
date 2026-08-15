<%
  my ($page, $widget, $list) = @_;
  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $consts = '';

  my ($min, $max) = ($widget->wparams->param('min'), $widget->wparams->param('max'));
  if (defined($min) || defined($max)) {
    $consts .= " min=\"$min\"" if defined($min);
    $consts .= " max=\"$max\"" if defined($max);
  } else {
    my ($minlength, $maxlength) = ($widget->wparams->param('minlength'), $widget->wparams->param('maxlength'));
    if (defined($minlength) || defined($maxlength)) {
      $consts .= " minlength=\"$minlength\"" if defined($minlength);
      $consts .= " maxlength=\"$maxlength\"" if defined($maxlength);
    }
  }
  my $pattern = $widget->wparams->param('pattern');
  $consts .= " pattern=\"$pattern\"" if defined($pattern);
  $consts .= ' disabled' if $widget->readonly;
  $consts .= ' required' if $widget->wparams->param('required');
%>
<div class="input-group mb-3">
  <button class="btn btn-outline-secondary dropdown-toggle" type="button" data-bs-toggle="dropdown" aria-expanded="false"></button>
  <ul class="dropdown-menu">
% for(my $i = 0; $i < @$list; $i += 2) {
%   if ( $list->[$i] eq '-----' ) {
    <li><hr class="dropdown-divider"></li>
%   } else {
%     if ($widget->readonly) {
    <li><a class="dropdown-item" href='#'><%== $list->[$i+1] %></a></li>
%     } else {
    <li><a class="dropdown-item" onclick="SomiUIUtil.set('<%= $ctrl_id %>', '<%== $list->[$i] %>')"><%== $list->[$i+1] %></a></li>
%     }
%   }
% }
  </ul>
  <input type="text" class="form-control" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $consts %>>
</div>
