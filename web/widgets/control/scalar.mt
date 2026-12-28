<%
  my ($page, $widget, $scalar) = @_;
  my $ctrl_id = $widget->id;
  my $scalar_name = $widget->wparams->param('name') // 'testScalar';
  my $units = $widget->wparams->param('units') // $widget->schemas->units($scalar_name) // '';
  my $default = $widget->wparams->param('default') // $widget->schemas->default($scalar_name) // '';
%>
<output id="<%= $ctrl_id %>"><%= $default %></output>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiScalarUIOutput } from "<%= $widget->import_uri('js/scalar.mjs') %>";

  const ctrl_id = "<%= $ctrl_id %>";
  somi.controls.add(ctrl_id, new SomiScalarUIOutput(ctrl_id, "<%= $scalar_name %>", "<%= $widget->schemas->type($scalar_name) %>", "<%= $units %>"));
</script>
