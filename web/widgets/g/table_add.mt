% # создание шаблона для шаблона для формы добавления новой записи
% use Mojo::Util qw(xml_escape);
% my ($schema) = @_;
% use genutils;
% use POSIX qw(strftime);
%%# Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из widgets/g/table_add.mt
%%# и схемы <%= $schema->{ '$id' } %>
%%# любые изменения внесенные в данный файл будут потеряны
%% my ($page, $widget) = @_;
%% my $formId = $widget->id . '-form';
<%
  # инициализируем инструменты
  my $gt = genutils->new;

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = $table_id =~ s/Table$/Entry/gr;

  # берем список свойств записи
  my $props = $schema->{ properties };

  # грузим список минимально требуемых полей
  my $required = {};
  foreach my $r (@{$schema->{ required } // []}) {
    $required->{ $r } = 1;
  }
%>
<form id="<%%= $formId %>">
{{somi.widgets.control.form.submit><%%= $page->widgets->make_wparams([ form => $formId ]) %>}}
  <input type=hidden id="recid" value="<%%== $widget->wparams->param('recid') %>">
<%
  my $order = $schema->{ order };
  my $weight = {};

  # вычисляем индекс поля для сортировки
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

  my @properties = sort { $weight->{ $a } <=> $weight->{ $b } } keys %$props;

  my $row_num = 0;

  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };
    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
    next unless $writeAllowed || $createAllowed;
    my $wt = $props->{ $pn }->{ title } || $pn;
    my $format = $props->{ $pn }->{ format } // '';
    my $req_info = $required->{ $pn } ? '&nbsp;<span class="text-info-emphasis">*</span>' : '';
%>
  <div class="row mb-3">
    <label for="<%%= $formId %>.<%= $pn %>" class="col-sm-2 col-form-label<%= ($row_num % 2) ? ' bg-body-tertiary' : '' %>">{=!<%== $wt %>!=}<%= $req_info %></label>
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
    if ($required->{ $pn }) {
      push @$add_attributes, ('required', 1);
    }

    if (exists($props->{ $pn }->{ widget })) {
      my $add_params = '';
      for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
        $add_params .= ', ';
        $add_params .= '\'' . $add_attributes->[$i] . '\' => \'' . xml_escape($add_attributes->[$i+1]) . '\'';
      }
%>
      {{<%= $props->{ $pn }->{ widget } %>><%%= $page->widgets->make_wparams( [ id => "$formId.<%= $pn %>", dataid => $formId, name => '<%= $pn %>', label => '{=!<%== $wt %>!=}'<%= $add_params %> ] ) %>}}
<%
    } else {
      my $add_params = '';
      for (my $i = 0; $i < scalar(@$add_attributes); $i+=2) {
        $add_params .= ' ';
        $add_params .= $add_attributes->[$i] . '="' . xml_escape($add_attributes->[$i+1]) . '"';
      }

      $add_params .= ' type="password"' if $format eq 'password';
%>
      <input class="form-control" id="<%%= $formId %>.<%= $pn %>" name="<%= $pn %>"<%= $add_params %> value="">
%   }
    </div>
  </div>
%   $row_num++;
% }
{{somi.widgets.control.form.submit><%%= $page->widgets->make_wparams([ form => $formId ]) %>}}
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

      init() {
        // создаем пустую запись
        this.#entry = new <%= $entry_id %>();
        this.#entry.defaults();

        // грузим данные в хранилище обмена
        let field_controller;
%  foreach my $pn (@properties) {
%    next if $props->{ $pn }->{ hide };
%    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%    next unless $writeAllowed || $createAllowed;
        field_controller = somi.controls.get("<%%= $formId %>.<%= $pn %>");
        if (field_controller) {
          somi.stash.add("<%%= $formId %>.<%= $pn %>", this.#entry.rec['<%= $pn %>']);
          field_controller.load(this.#entry.rec[<%= "\"$pn\"" %>]);
        } else {
          SomiUIUtil.set("<%%= $formId %>.<%= $pn %>", this.#entry.rec['<%= $pn %>']);
        }
%  }
        somi.stash.spawn('value', '<%%= $formId %>', this.#entry);

%  foreach my $pn (@properties) {
%    next if $props->{ $pn }->{ hide };
%    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%    next unless $writeAllowed || $createAllowed;
        field_controller = somi.controls.get("<%%= $formId %>.<%= $pn %>");
        if (field_controller) {
          field_controller.subscribe({
            onvalue: (data) => {
              somi.stash.add("<%%= $formId %>.<%= $pn %>", data);
            }
          });
        }
%  }
      }

      submit() {
        let entry2 = new <%= $entry_id %>();
% my @submit_fields;
% foreach my $pn (@properties) {
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $props->{ $pn } );
%   next unless $writeAllowed || $createAllowed;
%   push @submit_fields, $pn;
% }
        let fields = <%= $gt->perl_to_js(\@submit_fields) %>;
        for (const f of fields) {
          const field_controller = somi.controls.get("<%%= $formId %>." + f);
          if (field_controller) {
              const valid = field_controller.checkValidity();
              if (!valid) {
                alert(somi.locale.gettext("Invalid content of \"%s\" field").replace("%s", f));
                field_controller.focus();
                return;
              }
          } else {
            const elem = document.getElementById("<%%= $formId %>." + f);
            if (elem != null) {
              const valid = elem.checkValidity();
              if (!valid) {
                alert(somi.locale.gettext("Invalid content of \"%s\" field").replace("%s", f));
                elem.focus();
                return ;
              }
            }
          }
          entry2['set_' + f](SomiUIUtil.get("<%%= $formId %>." + f));
        }

        somi.properties.table("<%= $table_id %>").create(entry2.rec).then(
          (data) => {
            let entry = new <%= $entry_id %>(data.id, data.value);
            window.history.back();
          },
          (error) => {
            let message = error.response["message"];
            if ("details" in error.response) {
              message += ". " + error.response["details"];
            }
            somi.notification.show({
              titleIcon: 'exclamation-triangle',
              title: '{=!Adding error!=}',
              btn1_text: '{=!OK!=}',
              body: somi.locale.gettext(message)
            }).then((resolved) => { if (error.status === 401) somi.unauthorized() });
          }
        );
      }
    }
    somi.stash.add('<%%= $formId %>', new SomiFormData());
  }
</script>
