<%
my ($page, $widget, $part) = @_;

my $ctrl_id = $widget->id;
my $view_id = $ctrl_id . '.view';
my $edit_id = $ctrl_id . '.edit';

my $readonly = $widget->readonly ? 1 : 0;
%>
<div class="accordion" id="<%= $ctrl_id %>.parent">
  <div class="accordion-item">
    <h2 class="accordion-header" id="<%= $ctrl_id %>.headingOne">
      <button class="accordion-button collapsed" type="button" data-bs-toggle="collapse" data-bs-target="#<%= $ctrl_id %>.collapseOne" aria-expanded="false" aria-controls="<%= $ctrl_id %>.collapseOne">
        <div id="<%= $view_id %>"></div>
      </button>
    </h2>
    <div id="<%= $ctrl_id %>.collapseOne" class="accordion-collapse collapse" aria-labelledby="<%= $ctrl_id %>.headingOne" data-bs-parent="#<%= $ctrl_id %>.parent">
      <div class="accordion-body">
{{somi.widgets.control.dicom.<%= $part %>.syntaxes><%= $page->widgets->make_wparams( [ id => "$edit_id", readonly => $readonly ] )%>}}
      </div>
    </div>
  </div>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
  import { SomiDicomUID } from "#somi/dicom/uid.mjs";
  import { SomiDicomConformanceSCU, SomiDicomConformanceSCP } from "#somi/dicom/conformance.mjs";
  import { SomiSyntaxConfiguration } from "#somi/dicom/syntaxconf.mjs";

  const ctrl_id = "<%= $ctrl_id %>";
  const view_id = "<%= $view_id %>";
  const edit_id = "<%= $edit_id %>";

  class Controller extends SomiUIControl {
    // идентификатор элемента описывающего текущее состояние конфигурации
    #view_control_id;

    // идентификатор элемента управляющего редактированием
    #edit_control_id;

    // словарь поддерживаемых классов и их свойства
    #conformance;

    constructor(conformance, view_control_id, edit_control_id, options) {
      super(options);

      this.#conformance = conformance;
      this.#view_control_id = view_control_id;
      this.#edit_control_id = edit_control_id;
    }

    init() {
      if (!super.init())
        return false;

      // подписываемся на событие изменения данных от элемента редактирования
      somi.controls.get(this.#edit_control_id).subscribe({
        // data - SomiSyntaxConfiguration
        onvalue: (data) => {
          const classes = data.to_object();
          // посылаем данные подписчикам
          this.next(classes);
          // обновляем общую информацию
          this.#update_info(data);
        }
      });
    }

    load(data) {
      // преобразуем в класс конфигурации синтаксисов
      const classes = new SomiSyntaxConfiguration(data);

      // посылаем их редактору
      somi.controls.get(this.#edit_control_id).load(classes);
      // обновляем общую информацию
      this.#update_info(classes);
      this.next(data);
    }

    #update_info(config) {
      // количество новых относительно conformance классов
      let numUnknownSOPClasses = 0;
      // количество стандартных относительно conformance классов
      let numStandardSOPClasses = 0;
      // количество измененных пользователем классов
      let numModifiedSOPClasses = 0;
      // количество полностью выключенных классов (относительно conformance)
      let numDisabledSOPClasses = 0;

      // перебираем все классы в конфигурации
      for (const uid in config.classes) {
        // известный класс ?
        if (!this.#conformance.supported(uid)) {
          numUnknownSOPClasses++;
          continue;
        }
        const abstract_syntax = config.get(uid);
        // полностью соответствует conformance ?
        if (this.#conformance.same(uid, abstract_syntax)) {
          numStandardSOPClasses++;
          continue;
        }
        numModifiedSOPClasses++;
        if (!abstract_syntax.enabled || !abstract_syntax.has_enabled)
          numDisabledSOPClasses++;
      }

      // все классы не описанные в конфигурации но существующие в таблицы Conformance считаются стандартными
      for (const uid in this.#conformance.classes) {
        if (!config.supported(uid))
          numStandardSOPClasses++;
      }

      const num_total = numUnknownSOPClasses + numStandardSOPClasses + numModifiedSOPClasses;
      let info = somi.locale.ngettext("%d class", "%d classes", num_total).replace("%d", num_total.toString());

      if (numUnknownSOPClasses || numModifiedSOPClasses) {
        let info2 = '';

        if (numStandardSOPClasses) {
          if (info2.length)
            info2 += ", ";
          info2 += "<span class=\"text-success\">" + somi.locale.ngettext("%d standard", "%d standard", numStandardSOPClasses).replace("%d", numStandardSOPClasses) + "</span>";
        }

        if (numUnknownSOPClasses) {
          if (info2.length)
            info2 += ", ";
          info2 += "<span class=\"text-warning\">" + somi.locale.ngettext("%d additional", "%d additional", numUnknownSOPClasses).replace("%d", numUnknownSOPClasses) + "</span>";
        }

        if (numDisabledSOPClasses) {
          if (info2.length)
            info2 += ", ";
          info2 += "<span class=\"text-danger\">" + somi.locale.ngettext("%d disabled", "%d disabled", numDisabledSOPClasses).replace("%d", numDisabledSOPClasses) + "</span>";
        }

        if (numModifiedSOPClasses > numDisabledSOPClasses) {
          if (info2.length)
            info2 += ", ";
          info2 += "<span class=\"text-info\">" + somi.locale.ngettext("%d modified", "%d modified", numModifiedSOPClasses - numDisabledSOPClasses).replace("%d", numModifiedSOPClasses - numDisabledSOPClasses) + "</span>";
        }

        info += " ( " + info2 + " )";
      } else {
        info += " ( " + somi.locale.gettext("default configuration") + " )";
      }

      document.getElementById(this.#view_control_id).innerHTML = info;
    }
  }

  const controller = new Controller(new <%= ($part eq 'scu') ? 'SomiDicomConformanceSCU' : 'SomiDicomConformanceSCP' %>(), view_id, edit_id, { readonly: <%= $readonly %> });

  somi.controls.add(ctrl_id, controller);
</script>
