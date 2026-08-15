<%
# шаблон отрисовки списка выбранных аккаунтов
# управлением логикой работы элементов занимается класс SomiUIAccounts из js/accounts_ctrl.js
  use SOMI::Widgets::Util;

  my ($page, $widget, $accounts) = @_;
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? ' disabled' : '';

  # сортируем известные аккануты по типу и идентификатору
  my @local_accounts = sort {
    my $r = $accounts->{$a}->{type} cmp $accounts->{$b}->{type};
    return $r unless $r == 0;
    $accounts->{$a}->{id} cmp $accounts->{$b}->{id};
  } keys(%$accounts);
%>
<table class="table" id="<%= $ctrl_id %>.table">
<thead>
  <tr>
    <th scope="col"></th>
    <th scope="col">{=!Type!=}</th>
    <th scope="col">{=!Source!=}</th>
    <th scope="col">{=!ID!=}</th>
    <th scope="col">{=!Details!=}</th>
  </tr>
</thead>
<tbody>
% for (my $i = 0; $i < scalar(@local_accounts); $i++) {
%   my $input_id = $ctrl_id . '.' . $local_accounts[$i];
    <td>
      <input id="<%== $input_id %>" type="checkbox" value="1"<%= $readonly %>>
    </td>
    <th scope="row"><%== $accounts->{$local_accounts[$i]}->{type} %></th>
    <td><%== $accounts->{$local_accounts[$i]}->{source} %></td>
    <td><%== $accounts->{$local_accounts[$i]}->{id} %></td>
    <td width="100%"><%== $accounts->{$local_accounts[$i]}->{name} %></td>
  </tr>
% }
  <tr>
    <th scope="row" colspan=5>{=!Other!=}</th>
  </tr>
  <tr>
    <td colspan="5">
      <input id="<%= $ctrl_id %>_other" type="text" class="form-control" maxlength="256"<%= $readonly %>>
    </td>
  </tr>
</tbody>
</table>
<script type="module">
  import { SomiUIAccounts } from "<%= $widget->import_uri('js/accounts_ctrl.mjs') %>";

  let known_accounts = <%= SOMI::Widgets::Util::perl_to_js $accounts %>;

  somi.controls.add( "<%= $ctrl_id %>",
        new SomiUIAccounts(known_accounts, "<%= $widget->id %>",
          {
            readonly: <%= $widget->readonly %>
          })
  );
</script>
