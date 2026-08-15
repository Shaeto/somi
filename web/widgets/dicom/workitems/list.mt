<%
  my ($page, $widget) = @_;

  my $baseId = $widget->id;
  my $storage = "default";
  my $workitem_list_ctrl_id = "$baseId-$storage";
%>
<small>
<table id="<%= $workitem_list_ctrl_id %>" class="table table-striped" style="width:100%">
</table>
</small>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiWorkitemTable } from "<%= $widget->import_uri('js/list.mjs') %>";

  somi.controls.add('<%= $baseId %>', new SomiWorkitemTable("<%= $workitem_list_ctrl_id %>", "default"));
</script>
