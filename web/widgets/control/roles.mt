%# шаблон отрисовки списка областей ограничения доступа (ролей)
%# управлением логикой работы элементов занимается класс SomiUIRoles из js/roles_ctrl.js
% use SOMI::Scopes::List;
% use SOMI::Widgets::Util;
% my ($page, $widget) = @_;
% my $ctrl_id = $widget->id;
% my $scopes_list = $SOMI::Scopes::List::List;
% my $scopes_view = $SOMI::Scopes::List::View;
% my $readonly = $widget->readonly ? ' disabled' : '';
<table class="table" id="<%= $ctrl_id %>.table">
<tbody>
% for (my $i = 0; $i < scalar(@$scopes_view); $i++) {
%   my $row = $scopes_view->[$i];
%   for (my $j = 0; $j < scalar(@$row); $j++) {
  <tr>
%     if ($j == 0) {
    <th scope="row" colspan=3><%== $row->[$j] %></th>
%       next;
%     }
%    my $input_id = $ctrl_id . '.' . $row->[$j];
    <td>
      <select id="<%= $input_id %>"<%= $readonly %>>
        <option value="none">{=!no access!=}</option>
        <option value="read">{=!read only!=}</option>
        <option value="write">{=!full access!=}</option>
      </select>
    </td>
    <th scope="row"><%= $row->[$j] %></th>
    <td width="100%"><%== $scopes_list->{ $row->[$j] }->{ description } %></td>
  </tr>
%   }
% }
  <tr>
    <th scope="row" colspan=3>{=!Other!=}</th>
  </tr>
  <tr>
    <td colspan="3">
      <input id="<%= $ctrl_id %>_other" type="text" class="form-control" maxlength="256"<%= $readonly %>>
    </td>
  </tr>
</tbody>
</table>
<script type="module">
  import { SomiUIRoles } from "<%= $widget->import_uri('js/roles_ctrl.mjs') %>";

  let known_scopes = <%= SOMI::Widgets::Util::perl_to_js $scopes_list %>;

  somi.controls.add( "<%= $ctrl_id %>",
        new SomiUIRoles(known_scopes, "<%= $widget->id %>",
          {
            readonly: <%= $widget->readonly %>
          })
  );
</script>
