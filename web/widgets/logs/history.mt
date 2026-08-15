<%
# шаблон отрисовки результатов выборки по журналам
  my ($page, $widget) = @_;

  my $baseId = $widget->id;
%>
<small>
<table id="<%= $baseId %>-table" class="table table-striped" style="width: 100%">
  <thead>
    <tr>
      <th>{=!Date/Time!=}</th>
      <th>{=!Level!=}</th>
      <th style="width: 100%">{=!Message!=}</th>
    </tr>
  </thead>
  <tbody></tbody>
</table>
</small>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiLogHistoryTable } from "<%= $widget->import_uri('js/history.mjs') %>";

  const ctrl_id = "<%= $baseId %>-table";

  const settings = {
    search: {}
  }

% my @search_wparams = ('cid', 'severity', 'start_time', 'end_time');
% foreach my $wname (@search_wparams) {
%   my $wvalue = $widget->wparams->param($wname);
%   if (defined($wvalue) && length($wvalue)) {
    settings.search.<%= $wname %> = "<%= $wvalue %>";
%   }
% }
  somi.controls.add("<%= $baseId %>", new SomiLogHistoryTable(ctrl_id, settings), { gcid: ctrl_id });
</script>
