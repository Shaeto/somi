<%
use SOMI::Dicom::UID::Prop;
use SOMI::Dicom::Conformance;
use SOMI::Widgets::Util;
use SOMI::Dicom::UID::Utils;

my ($page, $widget, $part) = @_;

my $loc = $page->locale_messages;
my $ctrl_id = $widget->id;
my $table_id = $ctrl_id . '.xfer.table';
my $readonly = $widget->readonly ? 1 : 0;

# формируем список групп, классов и синтаксисов
my $supported_classes = ($part eq 'scu') ? SOMI::Dicom::Conformance->new->scu_classes : SOMI::Dicom::Conformance->new->scp_classes;
my (%groups, %classes);
foreach (keys %$supported_classes) {
  my $prop = $SOMI::Dicom::UID::Prop::Mapping{$_};
  my $item = { uid => $_, xfer => $supported_classes->{ $_ } };
  if (defined $prop) {
    $item->{ name } = $prop->{ name };
    $item->{ group } = $prop->{ subType };
  } else {
    $item->{ name } = $_;
    $item->{ group } = 'other';
  }
  $classes{$_} = $item;
  $groups{$item->{ group }} = { uid => $item->{ group }, name => $item->{ group } };
}
if (!$readonly) {
  $classes{'[Storages]'} = { name => '{=!All Storage Classes!=}', uid => [ map { $classes{$_}->{ group } eq 'Storage' ? $_ : () } keys %classes ], group => 'Storage' };
}

# сортировка списка абстрактных синтаксисов (классов)
my @sorted_classes = sort {
  my $rc;
#  $rc = $a->{ group } cmp $b->{ group };
#  return $rc unless $rc == 0;

  my $ra = ref($a->{ uid });
  my $rb = ref($b->{ uid });

  if (length($ra) || length($rb)) {
    return $rb cmp $ra;
  }

  $rc = SOMI::Dicom::UID::Utils::compare($a->{ uid }, $b->{ uid });
  return $rc;
} values %classes;
# сортировка груп по имени
my @sorted_groups = sort { $a->{ uid } cmp $b->{ uid } } values %groups;
unshift(@sorted_groups, { uid => '', name => '{=!All!=}' });
%>
<div class="row">
<div class="input-group input-group-sm mb-3">
  <button class="btn btn-outline-secondary dropdown-toggle" type="button" data-bs-toggle="dropdown" aria-expanded="false">{=!Group!=}:</button>
  <ul class="dropdown-menu" id="<%= $ctrl_id %>.group.list">
% foreach (@sorted_groups) {
    <li><a class="dropdown-item" data-somi-value="<%== $_->{ uid } %>"><%== $_->{ name } %></a></li>
% }
  </ul>
  <span class="form-control" style="max-width: 10em" aria-label="{=!Group!=}" id="<%= $ctrl_id %>.group.list.title"></span>
  <button class="btn btn-outline-secondary dropdown-toggle" type="button" data-bs-toggle="dropdown" aria-expanded="false">{=!SOP Class!=}:</button>
  <ul class="dropdown-menu" id="<%= $ctrl_id %>.class.list" style="overflow-y: scroll; max-height: 22em">
% foreach (@sorted_classes) {
    <li>
%   if (ref($_->{ uid }) eq 'ARRAY') {
      <a class="dropdown-item d-flex justify-content-between align-items-start" data-somi-value="<%= join(',', @{$_->{ uid }}) %>" data-somi-group="<%= $_->{ group } %>">
       <div class="ms-2 me-auto">
         <div class="fw-bold"><%= sprintf($loc->ngettext('Group of one class', 'Group of %d classes', scalar(@{$_->{ uid }})), scalar(@{$_->{ uid }})) %></div>
         <%== $_->{ name } %>
       </div>
%   } else {
      <a class="dropdown-item d-flex justify-content-between align-items-start" data-somi-value="<%= $_->{ uid } %>" data-somi-group="<%= $_->{ group } %>">
       <div class="ms-2 me-auto">
         <div class="fw-bold"><%= $_->{ uid } %></div>
         <%== $_->{ name } %>
       </div>
%   }
       <div data-somi-name="info">
       </div>
      </a>
    </li>
% }
  </ul>
  <span class="form-control d-flex justify-content-between align-items-start" aria-label="{=!SOP Class!=}" id="<%= $ctrl_id %>.class.list.title"></span>
  <button class="btn btn-outline-secondary" type="button" id="<%= $ctrl_id %>.class.reset" title="{=!Reset configuration of the selected class!=}"<%= $readonly ? ' disabled' : '' %>>{=!Reset Class!=}</button>
</div>
</div>
<div class="row">
<style>
/* Disable highlighting of selected items in the datatables */
table.table.dataTable > tbody > tr.selected.dt-select-no-highlight > * {
    box-shadow: none;
    color: var(--bs-table-color-state,var(--bs-table-color-type,var(--bs-table-color)));
}
table.table.dataTable.table-striped > tbody > tr:nth-of-type(2n+1).selected.dt-select-no-highlight > * {
    box-shadow: inset 0 0 0 9999px rgba(var(--dt-row-stripe), 0.05)
}
</style>
</small>
<table id="<%= $table_id %>" class="table table-striped" style="width: 100%">
  <thead>
    <tr>
      <th style="width: 1%" title="{=!Transfer Syntax Priority!=}">{=!Prio!=}</th>
      <th></th>
      <th title="{=!Transfer Syntax UID!=}">{=!UID!=}</th>
      <th title="{=!Transfer Syntax Name!=}">{=!Name!=}</th>
    </tr>
  </thead>
  <tbody></tbody>
</table>
</small>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import * as uidprops from "#somi/dicom/uid/prop.mjs";
  import { SomiDicomUID } from "#somi/dicom/uid.mjs";
  import { SomiSyntaxConfiguration, SomiAbstractSyntax, SomiTransferSyntax } from "#somi/dicom/syntaxconf.mjs";
  import { SomiDicomConformanceSCU, SomiDicomConformanceSCP } from "#somi/dicom/conformance.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";

  const ctrl_id = "<%= $ctrl_id %>";
  const table_id = "<%= $table_id %>";

  let group_uid;
  let class_uid;

  // управляющий класс
  class Controller extends SomiUIControl {
    // идентификатор таблицы
    #table_id;

    // экземпляр таблицы
    #table;

    // словарь поддерживаемых классов и их свойства
    #conformance;

    // текущее состояние дерева конфигурации
    #conf_classes;

    // массив идентификаторов группы классов
    #uids;

    constructor(conformance, table_id, options) {
      super(options);

      this.#conformance = conformance;
      this.#conf_classes = {};
      this.#table_id = table_id;
    }

    init() {
      if (!super.init())
        return false;

      this.#table = $(document.getElementById(this.#table_id)).DataTable({
        columnDefs: [
          {
            searchable: true,
            orderable: true,
            targets: 0,
          },
        ],
        columns: [
          { data: "priority" },
          {
            data: null,
            searchable: false,
            orderable: false,
            render: DataTable.render.select(),
          },
          { data: "uid" },
          { data: "name" },
        ],
        layout: {
          topStart: {
            div: {
              id: this.#table_id + '-class-info'
            }
          },
        },
        order: [[0, "asc"]],
        info: false,
        paging: false,
        ordering: true,
        typeDetect: false,
        select: {
          style: "multi",
          info: false,
          selector: "td:nth-child(2)",
          className: "selected dt-select-no-highlight",
          toggleable: this.is_readonly() ? false : true,
          headerCheckbox: this.is_readonly() ? false : true,
        },
        searching: true,
        rowReorder: {
          enable: this.is_readonly() ? false : true,
          dataSrc: "priority"
        },
        language: somi.locale.datatable,
      });

      this.#table.on('row-reordered', (e, diff, edit) => {
        this.apply(this.#uids, this.#table.rows().data());
      });

      // в режиме просмотра запрещаем выбирать элементы
      this.#table.on("user-select", (e, dt, type, cell, originalEvent) => {
        if (this.is_readonly())
          e.preventDefault();
      });

      this.#table.on("select", (e, dt, type, indexes) => {
        if (type === "row") {
          let changed = false;
          dt.rows().every(function (rowIdx, tableLoop, rowLoop) {
            var d = this.data();
            const row_selected = this.selected();
            if (row_selected !== d.enabled) {
              d.enabled = row_selected;
              changed = true;
            }
          });
          if (changed) {
            this.apply(this.#uids, dt.rows().data());
          }
        }
      });

      this.#table.on("deselect", (e, dt, type, indexes) => {
        if (type === "row") {
          let changed = false;
          dt.rows().every(function (rowIdx, tableLoop, rowLoop) {
            var d = this.data();
            const row_selected = this.selected();
            if (row_selected !== d.enabled) {
              d.enabled = row_selected;
              changed = true;
            }
          });
          if (changed) {
            this.apply(this.#uids, dt.rows().data());
          }
        }
      });
      return true;
    }

    // начальная загрузка данных элемента
    load(data) {
      this.#conf_classes = data || {};
      updateClassesInfo(this.#conformance, this.#conf_classes);
      showActive();
    }

    // сохраняем изменения в переменной и уведомляем подписчиков
    apply(uids, rows_data) {
      for (const uid of uids) {
        // формируем массив синтаксисов для указанного класса на основе данных таблицы
        // 1. карта перестановок индексов на основе поля приоритета
        let xfr_prio_indexes = [];
        for (let i = 0; i < rows_data.length; i++) {
          xfr_prio_indexes.push([i, rows_data[i].priority]);
        }
        xfr_prio_indexes.sort(function (a, b) {
          return a[1] - b[1];
        });
        // 2. согласно приоритетам собираем астрактный класс и его синтаксисы
        let aclass = new SomiAbstractSyntax(uid);
        for (let i = 0; i < xfr_prio_indexes.length; i++) {
          const xfer = rows_data[xfr_prio_indexes[i][0]];
          aclass.add(new SomiTransferSyntax(xfer.uid, xfer.enabled));
        }
        // теперь нужно проверить совпадение результата с DICOM conformance
        if (!this.#conformance.supported(uid) || !this.#conformance.same(aclass)) {
          // класс нам неизвестен или пользователь внёс изменения, придётся сохранять

          // проверяем есть ли хоть один включеный синтаксис
          if (!aclass.has_enabled) {
            // для класс у которого все синтаксисы выключены удаляем все содержимое и выставляем признак запрета
            aclass.clear();
            aclass.disable();
          }
          this.#conf_classes.add(aclass);
        } else {
          // результат полностью совпадает с документацией, поэтому убираем ветку полностью из конфигурации
          this.#conf_classes.del(uid);
        }
        updateClassInfo(this.#conformance, aclass);
      }
      this.next(this.#conf_classes);
    }

    // загрузить данные класс(ов) в таблицу синтаксисов данных
    activate(uid) {
      this.#uids = undefined;
      this.#table_class_info('');
      this.#table.clear();

      const uids = Array.isArray(uid) ? uid : uid.split(',');

      if (uids.length === 0 || !this.#conformance.supported(uids[0])) return false;

      this.#uids = uids;

      let xfr_syntaxes = [];

      let priority = 1;

      if (this.#conf_classes.supported(this.#uids[0])) {
        // класс есть в конфигурации
        const abstract_syntax = this.#conf_classes.get(this.#uids[0]);
        if (abstract_syntax.enabled && abstract_syntax.length) {
          for (const e of abstract_syntax) {
            let xfr = { uid: e.uid, enabled: e.enabled };
            if (xfr.uid === undefined)
              continue;

            if (xfr.uid in uidprops.Mapping) {
              xfr.name = uidprops.Mapping[xfr.uid].name;
            } else {
              xfr.name = xfr.uid;
            }

            xfr.priority = priority++;
            xfr_syntaxes.push(xfr);
          }
        } else {
          // класс выключен - показываем в выключенном состоянии все что есть в списке поддерживаемых
          const conformance_abstract_syntax = this.#conformance.get(this.#uids[0]);
          for (const e of conformance_abstract_syntax) {
            let xfr = { uid: e.uid, enabled: false };
            if (xfr.uid === undefined)
              continue;

            if (xfr.uid in uidprops.Mapping) {
              xfr.name = uidprops.Mapping[xfr.uid].name;
            } else {
              xfr.name = xfr.uid;
            }

            xfr.priority = priority++;
            xfr_syntaxes.push(xfr);
          }
        }
      } else if (this.#conformance.supported(this.#uids[0])) {
        // uid нет в конфиге значит считаем что разрешены все что есть в словаре поддерживаемых
        const abstract_syntax = this.#conformance.get(this.#uids[0]);
        for (const e of abstract_syntax) {
          let xfr = { uid: e.uid, enabled: e.enabled };

          if (xfr.uid in uidprops.Mapping) {
            xfr.name = uidprops.Mapping[xfr.uid].name;
          } else {
            xfr.name = xfr.uid;
          }

          xfr.priority = priority++;
          xfr_syntaxes.push(xfr);
        }
      } else {
      }

      if (this.#uids.length > 1) {
        this.#table_class_info("<span class=\"text-warning\">" + somi.locale.gettext("list defines the configuration of a group of %d classes").replace("%d", this.#uids.length) + "</span>");
      } else {
        this.#table_class_info("<span class=\"text-info\">" + somi.locale.gettext("class %s configuration").replace("%s", this.#uids[0]) + "</span>");
      }

      this.#table.rows
        .add(xfr_syntaxes)
        .rows(function (idx, data, node) {
          return data.enabled;
        })
        .select()
        .draw();

      return true;
    }

    // сброс конфигурации текущей выбранной группы классов до состояния указанного в Conformance
    reset() {
      if (this.#uids.length === 0)
        return;

      let changed = false;

      for (const uid of this.#uids) {
        if (this.#conformance.supported(uid)) {
          const aclass = this.#conformance.get(uid);
          this.#conf_classes.del(uid);
          updateClassInfo(this.#conformance, aclass);
          changed = true;
        }
      }
      if (changed) {
        this.activate(this.#uids);
        this.next(this.#conf_classes);
      }
    }

    #table_class_info(html) {
      const id = this.#table_id + '-class-info';
      const element = document.getElementById(id);
      if (element) {
         element.innerHTML = html;
      }
    }
  }

  // в зависимости от типа элемента грузим описание поддерживаемых классов
  let control = new Controller(new <%= ($part eq 'scu') ? 'SomiDicomConformanceSCU' : 'SomiDicomConformanceSCP' %>(), table_id, { readonly: <%= $readonly %> });
  somi.controls.add("<%= $ctrl_id %>", control);

  // обновляем сводную информацию о состоянии всех классов
  function updateClassesInfo(conformance, configuration) {
    for (const uid in configuration.classes) {
      updateClassInfo(conformance, configuration.get(uid));
    }
    for (const uid in conformance.classes) {
      if (!configuration.supported(uid))
        updateClassInfo(conformance, conformance.get(uid));
    }
  }

  // обновляем сводную информацию о состоянии одного класса
  function updateClassInfo(conformance, abstract_syntax) {
    const uid = abstract_syntax.uid;

    const classList = document.getElementById(ctrl_id + ".class.list");

    if (classList) {
      const classes = classList.querySelectorAll("[data-somi-value]");

      for (let i = 0; i < classes.length; i++) {
        const element = classes[i];

        if (element.getAttribute("data-somi-value") === uid) {
          const info = element.querySelector("[data-somi-name=info]");
          if (info) {
            let infoHTML = '';
            if (!conformance.supported(uid)) {
              infoHTML += "<span class=\"badge text-bg-warning rounded-pill\">" + somi.locale.gettext("add.") + "</span>";
            } else if (!conformance.same(abstract_syntax)) {
              if (!abstract_syntax.enabled) {
                  infoHTML += "<span class=\"badge text-bg-danger rounded-pill\">" + somi.locale.gettext("off") + "</span>";
              } else {
                let num_disabled = 0;
                for (const xfr of abstract_syntax) {
                  if (!xfr.enabled)
                    num_disabled++;
                }
                if (num_disabled < abstract_syntax.length) {
                  infoHTML += "<span class=\"badge text-bg-info rounded-pill\">" + (abstract_syntax.length - num_disabled).toString() + "/" + abstract_syntax.length.toString() + "</span>";
                } else {
                  infoHTML += "<span class=\"badge text-bg-danger rounded-pill\">0/" + abstract_syntax.length.toString() + "</span>";
                }
              }
            }
            info.innerHTML = infoHTML;
          }

          if (uid === class_uid) {
            // элемент содержащий текущий выбранный класс тоже нужно обновить
            const classListTitle = document.getElementById(ctrl_id + ".class.list.title");
            if (classListTitle) {
              classListTitle.innerHTML = element.innerHTML;
            }
          }
          break;
        }
      }
    }
  }

  // логика обработки выбора элементов списков групп и классов
  function showActive() {
    const groupList = document.getElementById(ctrl_id + ".group.list");
    const groupListTitle = document.getElementById(ctrl_id + ".group.list.title");

    if (groupList && groupListTitle) {
      const groups = groupList.querySelectorAll("[data-somi-value]");

      if (group_uid === undefined) group_uid = groups[0].getAttribute("data-somi-value");

      for (let i = 0; i < groups.length; i++) {
        const element = groups[i];

        if (element.getAttribute("data-somi-value") === group_uid) {
          groupListTitle.innerHTML = element.innerHTML;
          break;
        }
      }
    }

    const classList = document.getElementById(ctrl_id + ".class.list");
    const classListTitle = document.getElementById(ctrl_id + ".class.list.title");

    if (classList && classListTitle) {
      const classes = classList.querySelectorAll("[data-somi-value]");

      let first_selectable_class = "";

      for (let i = 0; i < classes.length; i++) {
        const element = classes[i];

        if (group_uid.length === 0 || element.getAttribute("data-somi-group") === group_uid) {
          if (!first_selectable_class.length) first_selectable_class = element.getAttribute("data-somi-value");
          element.classList.remove("d-none");
        } else {
          element.classList.add("d-none");
          if (element.getAttribute("data-somi-value") === class_uid) {
            class_uid = undefined;
          }
        }
      }

      if (class_uid === undefined || class_uid.length === 0) {
        class_uid = first_selectable_class;
      }

      for (let i = 0; i < classes.length; i++) {
        const element = classes[i];

        if (element.getAttribute("data-somi-value") === class_uid) {
          classListTitle.innerHTML = element.innerHTML;
          break;
        }
      }
    }
    control.activate(class_uid);
  }

  window.addEventListener("DOMContentLoaded", () => {
    const groupList = document.getElementById(ctrl_id + ".group.list");
    groupList.querySelectorAll("[data-somi-value]").forEach((toggle) => {
      toggle.addEventListener("click", () => {
        group_uid = toggle.getAttribute("data-somi-value");
        showActive();
      });
    });

    const classList = document.getElementById(ctrl_id + ".class.list");
    classList.querySelectorAll("[data-somi-value]").forEach((toggle) => {
      toggle.addEventListener("click", () => {
        class_uid = toggle.getAttribute("data-somi-value");
        showActive();
      });
    });

    const btnReset = document.getElementById(ctrl_id + ".class.reset");
    btnReset.addEventListener("click", () => {
      control.reset();
    });
  });
</script>
