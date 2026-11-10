<%
# создание шаблона для шаблона для формы просмотра записи
use Mojo::Util qw(xml_escape);
use POSIX qw(strftime);
use genutils;
my ($schema) = @_;

# инициализируем инструменты
my $gt = genutils->new;

# получаем название записи из идентификатора схемы
my $table_id = $schema->{ '$id' };
$table_id =~ s/^.*\/([^\/]+)$/$1/g;
my $entry_id = $table_id =~ s/Table$/Entry/gr;

# берем список свойств записи
my $props = $schema->{ properties };
%>
%%# Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из widgets/g/table_view.mt
%%# и схемы <%= $schema->{ '$id' } %>
%%# любые изменения внесенные в данный файл будут потеряны
%%
%% my ($page, $widget) = @_;
%% my $formId = $widget->id . '-form';
%% my $recid = $widget->wparams->param('recid');
%% my $toolbar_params = $page->widgets->make_wparams([ recid => $recid, table_id => '<%= $table_id %>', can_edit => $page->user->roles->canWrite('<%= $schema->{ scope } %>') ? 1 : 0 ]);
<form id="<%%= $formId %>">
{{somi.widgets.control.form.view><%%= $toolbar_params %>}}
  <input type=hidden id="recid" value="<%%== $recid %>">
<%
  my $order = $schema->{ order };
  my $weight = {};

  # вычисляем индекс поля для сортировки
  # это используется для порядка инициализации и отображения
  foreach my $pn (keys %$props) {
    my $w = 0;

    if (defined($order)) {
      my $i = 0;
      for (; $i < scalar(@$order); $i++) {
        if ($order->[$i] eq $pn) {
          $w = $i + 1;
          last;
        }
      }
      $w = $i unless $w;
    }
    $w *= 1000 + ($props->{ $pn }->{ subid } // 0);
    $weight->{ $pn } = $w;
  }

  my $row_num = 0;

  foreach my $pn (sort { $weight->{ $a } <=> $weight->{ $b } } keys %$props) {
    next if $props->{ $pn }->{ hide };
    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
    next unless $readAllowed;
    my $wt = $props->{ $pn }->{ title } || $pn;
%>
  <div class="row mb-3">
    <label for="<%%= $formId %>.<%= $pn %>" class="col-sm-2 col-form-label<%= ($row_num % 2) ? ' bg-body-tertiary' : '' %>">{=!<%== $wt %>!=}</label>
    <div class="col-sm-10">
<%
    my $add_attributes = [];
    foreach my $attr (keys %{$props->{ $pn }}) {
      if (index($attr, 'data-') == 0) {
        push @$add_attributes, ($attr, $props->{ $pn }->{ $attr });
      }
    }

    if (exists($props->{ $pn }->{ minimum }) || exists($props->{ $pn }->{ maximum })) {
      if (exists($props->{ $pn }->{ minimum })) {
        push @$add_attributes, ('min',  $props->{ $pn }->{ minimum });
      }
      if (exists($props->{ $pn }->{ maximum })) {
        push @$add_attributes, ('max', $props->{ $pn }->{ maximum });
      }
    } else {
      if (exists($props->{ $pn }->{ minLength })) {
        push @$add_attributes, ('minlength', $props->{ $pn }->{ minLength });
      }
      if (exists($props->{ $pn }->{ maxLength })) {
        push @$add_attributes, ('maxlength', $props->{ $pn }->{ maxLength });
      }
    }

    if (exists($props->{ $pn }->{ pattern })) {
      push @$add_attributes, ('pattern', $props->{ $pn }->{ pattern });
    }

  if (exists($props->{ $pn }->{ widget })) {
    my $add_params = '';
    for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
      $add_params .= ', ';
      $add_params .= '\'' . $add_attributes->[$i] . '\' => \'' . xml_escape($add_attributes->[$i+1]) . '\'';
    }
%>
      {{<%= $props->{ $pn }->{ widget } %>><%%= $page->widgets->make_wparams( [ readonly => 1, id => "$formId.<%= $pn %>", dataid => $formId, name => '<%= $pn %>', label => '{=!<%== $wt %>!=}'<%= $add_params %> ] ) %>}}
<%
  } else {
    my $prop_type = $props->{ $pn }->{ type } // '';
    my $add_params = '';
    for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
      $add_params .= ' ';
      $add_params .= $add_attributes->[$i] . '="' . xml_escape($add_attributes->[$i+1]) . '"';
    }
    if ($prop_type eq 'object') {
%>    <textarea class="form-control" id="<%%= $formId %>.<%= $pn %>" name="<%= $pn %>"<%= $add_params %> value="" disabled></textarea>
<%
    } else {
%>    <input class="form-control" id="<%%= $formId %>.<%= $pn %>" name="<%= $pn %>"<%= $add_params %> value="" disabled>
%   }
% }
    </div>
  </div>
%    $row_num++;
%  }
{{somi.widgets.control.form.view><%%= $toolbar_params %>}}
</form>

<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIUtil } from "#somi/control.mjs";
  import { <%= $entry_id %> } from "<%%= $widget->import_uri('js/<%= $table_id %>.mjs') %>";

  {
    class SomiFormData {
      #recid;
      #entry;

      constructor(recid) {
        this.#recid = recid;
      }

      setTableRow(entry) {
        this.#entry = new <%= $entry_id %>(this.#recid, entry);

        let field_controller;
%  foreach my $pn (sort { $weight->{ $a } <=> $weight->{ $b } } keys %$props) {
%    next if $props->{ $pn }->{ hide };
%    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%    next unless $readAllowed;
        field_controller = somi.controls.get("<%%= $formId %>.<%= $pn %>");
        if (field_controller) {
          field_controller.load(this.#entry.rec[<%= "\"$pn\"" %>]);
        } else {
% if ($props->{ $pn }->{ type } eq 'boolean') {
          SomiUIUtil.set("<%%= $formId %>.<%= $pn %>", this.#entry.rec['<%= $pn %>']);
% } else {
          SomiUIUtil.set("<%%= $formId %>.<%= $pn %>", this.#entry['view_<%= $pn %>'](somi.locale));
% }
        }
%  }
        somi.stash.spawn('value', '<%%= $formId %>', this.#entry);
      }

      updateTableRow(entry) {
        // обновляем запись используя новые поля
        this.#entry.update(entry.value);
        // перерисовываем
        let field_controller;
%  foreach my $pn (sort { $weight->{ $a } <=> $weight->{ $b } } keys %$props) {
%    next if $props->{ $pn }->{ hide };
%    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%    next unless $readAllowed;
        field_controller = somi.controls.get("<%%= $formId %>.<%= $pn %>");
        if (field_controller) {
          field_controller.load(this.#entry.rec[<%= "\"$pn\"" %>]);
        } else {
% if ($props->{ $pn }->{ type } eq 'boolean') {
          SomiUIUtil.set("<%%= $formId %>.<%= $pn %>", this.#entry.rec['<%= $pn %>']);
% } else {
          SomiUIUtil.set("<%%= $formId %>.<%= $pn %>", this.#entry['view_<%= $pn %>'](somi.locale));
% }
        }
%  }
        somi.stash.spawn('value', '<%%= $formId %>', this.#entry);
      }

      init() {
        somi.properties.table("<%= $table_id %>").entry(this.#recid).subscribe(
          { onvalue: (data) => { this.setTableRow(data); },
            onset: (data) => { this.setTableRow(data); },
            onupdate: (data) => { this.updateTableRow(data); },
            onerror: (error) => {
              if (error.status === 401) {
                somi.logout();
                return;
              }

              somi.notification.show({
                titleIcon: 'exclamation-triangle',
                title: '{=!Load entry error!=}',
                btn1_text: '{=!OK!=}',
                body: somi.locale.gettext(error.response.message)
              }).then((resolved) => { window.history.back() });
            }
        });
      }
    }
    somi.stash.add('<%%= $formId %>', new SomiFormData('<%%== $recid %>'));
  }
</script>
