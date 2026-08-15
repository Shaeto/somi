<%
  my ($page, $widget) = @_;

  my $baseId = $widget->id;
  my $study_list_ctrl_id = "$baseId-table";
%>
<small>
<table id="<%= $study_list_ctrl_id %>" class="table table-striped" style="width:100%">
</table>
</small>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiStudyTable } from "<%= $widget->import_uri('js/list.mjs') %>";

  somi.controls.add('<%= $baseId %>', new SomiStudyTable("<%= $study_list_ctrl_id %>"), { gcid: "<%= $study_list_ctrl_id %>" });
</script>
