%# задача этого шаблона - сформировать основной элемент для хранения списка выбранных шифров (строка компактной записи) и таблицу чекбоксов для манипулирования списком
%# управлением логикой работы элементов занимается класс SomiUICipherSuites из js/cipher_suites.js
% use SOMI::Const::Cipher;
% use SOMI::Widgets::Util;
% my ($page, $widget) = @_;
% my $ctrl_id = $widget->id;
%# формируем список протоколов и шифров для отображения в таблице
% my $list = { };
% foreach my $key (sort { ($SOMI::Const::Cipher::Suites{$b}->{order} // 0) <=> ($SOMI::Const::Cipher::Suites{$a}->{order} // 0) } keys %SOMI::Const::Cipher::Suites) {
%   my $value = $SOMI::Const::Cipher::Suites{$key};
%   my $ver = $value->{version};
%   $list->{ $ver } = [ ] unless exists($list->{ $ver });
%   push @{ $list->{ $ver } }, $key;
% }
<div class="accordion" id="<%= $ctrl_id %>.parent">
  <div class="accordion-item">
    <h2 class="accordion-header" id="<%= $ctrl_id %>.headingOne">
      <button class="accordion-button collapsed" type="button" data-bs-toggle="collapse" data-bs-target="#<%= $ctrl_id %>.collapseOne" aria-expanded="false" aria-controls="<%= $ctrl_id %>.collapseOne">
        <div id="<%= $widget->id . '.view' %>"></div>
      </button>
    </h2>
    <div id="<%= $ctrl_id %>.collapseOne" class="accordion-collapse collapse" aria-labelledby="<%= $ctrl_id %>.headingOne" data-bs-parent="#<%= $ctrl_id %>.parent">
      <div class="accordion-body">
        <table class="table" style="font-size: 0.6rem">
          <thead>
% my @versions = sort { $a cmp $b } keys %$list;
% foreach my $ver (@versions) {
            <th scope="col"><%= $ver %></th>
% }
          </thead>
          <tbody>
% my $i = 0;
% my $flag = 0;
% do {
%   $flag = 0;
%   my @row;
%   for my $ver (@versions) {
%     my ($item_name, $item_id) = ('', '');
%     if ($i < scalar(@{$list->{ $ver }})) {
%       $item_id = $list->{ $ver }->[$i];
%       $item_name = $list->{ $ver }->[$i];
%       $flag = 1;
%     }
%     push @row, [ $item_name, $item_id ];
%   }
%   if ($flag) {
            <tr>
%     foreach my $j (@row) {
              <td>
%       my ($item_name, $item_id) = @$j;
%       if (length($item_id)) {
                <input type="checkbox" id="<%= $ctrl_id %>.view.<%== $item_id %>" value="<%== $item_id %>">
                <label id="<%= $ctrl_id %>.view.<%== $item_id %>.label" for="<%= $ctrl_id %>.view.<%== $item_id %>"><%== $item_name %></label>
%       }
              </td>
%     }
            </tr>
%   }
%   $i++;
% } while ($flag);
          </tbody>
        </table>
      </div>
    </div>
  </div>
</div>

% my $readonly = $widget->readonly ? 1 : 0;
<script type="module">
import { SomiUICipherSuites } from "<%= $widget->import_uri('js/cipher_suites.mjs') %>";
  {
    let profile_elem = document.querySelector('[data-somi-control="tls-profile"]');

    if (profile_elem != null) {
      let dict_cipher_suites = <%= SOMI::Widgets::Util::perl_to_js \%SOMI::Const::Cipher::Suites %>;
      let dict_cipher_profiles = <%= SOMI::Widgets::Util::perl_to_js \%SOMI::Const::Cipher::Profiles %>;

      somi.controls.add( "<%= $ctrl_id %>",
        new SomiUICipherSuites(dict_cipher_suites, dict_cipher_profiles, profile_elem.id, "<%= $widget->id %>.view",
          {
            readonly: <%= $readonly %>
          })
      );
    } else {
      // alarm !!!
    }
  }
</script>
