<%
  use SOMI::Widgets::Util;

  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;
  my $required = $widget->wparams->param('required') ? 1 : 0;

  my @device_list;
  if (!$readonly) {
    my ($data, $msg) = $page->config->get_table('aeRemoteTable');
    $data = [] unless defined($data);

    my @list;

    foreach my $entry (@{$data}) {
        my ( $id, $s ) = ($entry->{ id }, $entry->{ value });
        my $addr = $s->{'address'};
        push @list, $addr;
    }
    @device_list = sort { $a cmp $b } @list;
  }
%>
<div id="<%= $ctrl_id %>.entries">
</div>
<div id="<%= $ctrl_id %>.toolbar" class="input-group">
  <button type="button" class="btn btn-outline-secondary" id="<%= $ctrl_id %>.toolbar.add"<%= $readonly ? ' disabled' : '' %>>
    <svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" class="bi bi-plus-lg" viewBox="0 0 16 16">
      <path fill-rule="evenodd" d="M8 2a.5.5 0 0 1 .5.5v5h5a.5.5 0 0 1 0 1h-5v5a.5.5 0 0 1-1 0v-5h-5a.5.5 0 0 1 0-1h5v-5A.5.5 0 0 1 8 2"/>
    </svg>
  </button>
</div>
<template id="<%= $ctrl_id %>.destinationrow">
<div data-control="row-container">
  <div class="input-group" data-control="widget-container">
    <button type="button" title="{=!Add!=}" class="btn btn-sm btn-outline-secondary" data-control="btn-add">
      <svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" class="bi" viewBox="0 0 16 16">
        <path d="M8 4a.5.5 0 0 1 .5.5v3h3a.5.5 0 0 1 0 1h-3v3a.5.5 0 0 1-1 0v-3h-3a.5.5 0 0 1 0-1h3v-3A.5.5 0 0 1 8 4"/>
      </svg>
    </button>
    <button type="button" title="{=!Remove!=}" class="btn btn-sm btn-outline-secondary" data-control="btn-remove">
      <svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" class="bi" viewBox="0 0 16 16">
        <path d="M4 8a.5.5 0 0 1 .5-.5h7a.5.5 0 0 1 0 1h-7A.5.5 0 0 1 4 8"/>
      </svg>
    </button>
    <button type="button" title="{=!Move up!=}" class="btn btn-sm btn-outline-secondary" data-control="btn-up">
      <svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" class="bi" viewBox="0 0 16 16">
        <path fill-rule="evenodd" d="M7.776 5.553a.5.5 0 0 1 .448 0l6 3a.5.5 0 1 1-.448.894L8 6.56 2.224 9.447a.5.5 0 1 1-.448-.894z"/>
      </svg>
    </button>
    <button type="button" title="{=!Move down!=}" class="btn btn-sm btn-outline-secondary" data-control="btn-down">
      <svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" class="bi" viewBox="0 0 16 16">
        <path fill-rule="evenodd" d="M1.553 6.776a.5.5 0 0 1 .67-.223L8 9.44l5.776-2.888a.5.5 0 1 1 .448.894l-6 3a.5.5 0 0 1-.448 0l-6-3a.5.5 0 0 1-.223-.67"/>
      </svg>
    </button>
  </div>
</div>
</template>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
  import { SomiUIAddress } from "<%= $widget->import_uri('js/address.mjs') %>";

  const ctrl_id = "<%= $ctrl_id %>";

  // управляющий класс
  class Controller extends SomiUIControl {
    #last_entry_id = 0;
    #max_num = 30;
    #entries = [];

    constructor(options) {
      super(options);

    }

    init() {
      if (!super.init())
        return false;

      if (!this.is_readonly()) {
        document.getElementById(ctrl_id + '.toolbar.add').addEventListener("click", () => {
          this.add();
        });
      }
      return true;
    }

    load(data) {
      this.#clear();

      for (const address of data) {
        this.add(address);
      }
    }

    add(address, after_rowid) {
      const rowid = ctrl_id + '.entries.' + this.#last_entry_id++;
      const editor_id = rowid + ".address";

      // используем шаблон строки получателя
      const tmpl = document.getElementById(ctrl_id + '.destinationrow').content.cloneNode(true);
      const rc = tmpl.querySelector('[data-control="row-container"]');
      rc.id = rowid;
      rc.querySelector('[data-control="widget-container"]').id = editor_id;

      // определяем куда будем ставить новую запись
      let after_index = null, after_element = null;

      if (after_rowid !== undefined && after_rowid !== null) {
        for (let i = 0; i < this.#entries.length; i++) {
          if (this.#entries[i].rowid == after_rowid) {
            after_index = i;
            after_element = document.getElementById(this.#entries[i].rowid);
            break;
          }
        }
      }

      // сначала добавляем в DOM
      if (after_index !== null && after_element !== null) {
        after_element.after(rc);
      } else
        this.#entry_table.appendChild(rc);

      const dict_addresses = {
        registered: <%= SOMI::Widgets::Util::perl_to_js \@device_list %>
      };
      const controller = new SomiUIAddress(editor_id, dict_addresses,
        {
          profiles: [ "selector.anydicom", "selector.anydicomnet", "selector.anydicomweb", "selector.dicom", "selector.dicoms", "selector.dicomweb", "selector.dicomwebs",
                      "selector.s3", "selector.file" ],
          required: <%= $required %>, readonly: <%= $readonly %>
        });
      somi.controls.add(rowid, controller);
      controller.load((address === undefined || address === null) ? '' : address);

      // теперь добавляем запись в массив получателей
      if (after_index !== null && after_element !== null) {
        this.#entries.splice(after_index + 1, 0, { rowid: rowid, ctrl: controller, value: address });
      } else
        this.#entries.push({ rowid: rowid, ctrl: controller, value: address });

      if (!this.is_readonly()) {
        // запрашиваем у управляющего класса редактора записи подписку на событие изменения данных
        controller.subscribe( {
          onvalue: (data) => {
            for (const entry of this.#entries) {
              if (entry.rowid === rowid) {
                entry.value = data;
                break;
              }
            }
            this.#update_data();
          }
        });

        // подписываемся на кнопки управления записью
        rc.querySelector('[data-control="btn-add"]').addEventListener("click", () => {
          this.add('', rowid);
        });
        rc.querySelector('[data-control="btn-remove"]').addEventListener("click", () => {
          this.remove(rowid);
        });
        rc.querySelector('[data-control="btn-up"]').addEventListener("click", () => {
          this.moveup(rowid);
        });
        rc.querySelector('[data-control="btn-down"]').addEventListener("click", () => {
          this.movedown(rowid);
        });
      }

      this.#update_data();
      this.#update_buttons();
    }

    remove(rowid) {
      for (let i = 0; i < this.#entries.length; i++) {
        if (this.#entries[i].rowid == rowid) {
          const row = document.getElementById(rowid);
          this.#entry_table.removeChild(row);
          somi.controls.remove(rowid);
          this.#entries.splice(i, 1);
          break;
        }
      }
      this.#update_data();
      this.#update_buttons();
    }

    moveup(rowid) {
      for (let i = 0; i < this.#entries.length; i++) {
        if (this.#entries[i].rowid == rowid) {
          if (i > 0) {
            const row1 = document.getElementById(this.#entries[i-1].rowid);
            const row2 = document.getElementById(this.#entries[i].rowid);
            row1.parentElement.insertBefore(row2, row1);
            const c = this.#entries[i-1];
            this.#entries[i-1] = this.#entries[i];
            this.#entries[i] = c;
          }
          break;
        }
      }
      this.#update_data();
      this.#update_buttons();
    }

    movedown(rowid) {
      for (let i = 0; i < this.#entries.length; i++) {
        if (this.#entries[i].rowid == rowid) {
          if (i < (this.#entries.length - 1)) {
            const row1 = document.getElementById(this.#entries[i+1].rowid);
            const row2 = document.getElementById(this.#entries[i].rowid);
            row1.after(row2);
            const c = this.#entries[i+1];
            this.#entries[i+1] = this.#entries[i];
            this.#entries[i] = c;
          }
          break;
        }
      }
      this.#update_data();
      this.#update_buttons();
    }

    checkValidity() {
      for (let i = 0; i < this.#entries.length; i++) {
        const entry = this.#entries[i];
        if (!entry.ctrl.checkValidity())
          return false;
      }
      return true;
    }

    focus() {
      for (let i = 0; i < this.#entries.length; i++) {
        const entry = this.#entries[i];
        if (!entry.ctrl.checkValidity()) {
          entry.ctrl.focus();
          return this;
        }
      }
      if (this.#entries.length) {
        this.#entries[0].focus();
      }
      return this;
    }

    // очистить список адресов
    #clear() {
      for (const entry of this.#entries) {
        const row = document.getElementById(entry.rowid);
        this.#entry_table.removeChild(row);
        somi.controls.remove(entry.rowid);
      }
      this.#entries = [];
    }

    // собираем данные и отправляем подписчикам
    #update_data() {
      var data = [];
      for (let i = 0; i < this.#entries.length; i++) {
        const entry = this.#entries[i];
        if (entry.value !== undefined && entry.value !== null)
          data.push(entry.value);
      }
      this.next(data);
    }

    // изменение статусов кнопок управления записями согласно списку данных
    #update_buttons() {
      const main_tb = document.getElementById(ctrl_id + '.toolbar')
      if (this.#entries.length === 0) {
        if (main_tb.style.display == 'none')
          main_tb.style.display = 'initial';
      } else {
        if (main_tb.style.display != 'none')
          main_tb.style.display = 'none';
      }
      for (let i = 0; i < this.#entries.length; i++) {
        const row = document.getElementById(this.#entries[i].rowid);

        row.querySelector('[data-control="btn-add"]').disabled = this.#entries.length > this.#max_num;
        //row.querySelector('[data-control="btn-remove"]').disabled = false;
        row.querySelector('[data-control="btn-up"]').disabled = i == 0;
        row.querySelector('[data-control="btn-down"]').disabled = (i + 1) == this.#entries.length
      }
    }

    get #entry_table() {
      return document.getElementById(ctrl_id + '.entries');
    }
  }

  const controller = new Controller({ readonly: <%= $readonly %> });

  somi.controls.add(ctrl_id, controller);
</script>
