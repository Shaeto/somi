<%
  my ($page, $widget) = @_;

  my $baseId = $widget->id;
  my $StudyInstanceUID = $widget->wparams->param('StudyInstanceUID');
  my $storage = $widget->wparams->param('storage');
  my $series_list_ctrl_id = $baseId;
%>
<table id="<%= $series_list_ctrl_id %>" class="table table-striped small">
</table>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiStudySeriesTable } from "<%= $widget->import_uri('js/series.mjs') %>";

  somi.controls.add('<%= $baseId %>', new SomiStudySeriesTable("<%= $series_list_ctrl_id %>", "<%== $storage %>", "<%== $StudyInstanceUID %>"), { gcid: "<%= $series_list_ctrl_id %>" });
</script>
