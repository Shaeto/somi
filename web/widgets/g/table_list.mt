%# создание шаблона для шаблона для формы просмотра содержимого таблицы
%use Mojo::Util qw(xml_escape);
%use POSIX qw(strftime);
%my ($schema) = @_;
%%# Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>] из widgets/g/table_list.mt
%%# и схемы <%= $schema->{ '$id' } %>
%%# любые изменения внесенные в данный файл будут потеряны
<%
  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = $table_id =~ s/Table$/Entry/gr;

  # берем список свойств записи
  my $props = $schema->{ properties };
  # берем список полей предназначенных для табличного просмотра
  my $list = $schema->{ list };
%>
%% my ($page, $widget) = @_;
%% my $tableId = $widget->id . '-table';
%% my $details_wid = 'somi.widgets.config.<%= $table_id %>.details';
%% my $details_exists = $page->widgets->exists($details_wid);
<div class="container">
  <div class="row align-items-center">
    <div class="col">
      <small>
      <table id="<%%= $tableId %>" class="table table-striped" style="width: 100%">
        <thead>
          <tr>
            <th>#</th>
<%
 foreach my $pn (@$list) {
   my $prop = $props->{ $pn };
   my $title;
   if (exists($prop->{ title })) {
     $title = '{=!' . xml_escape($prop->{ title }) . '!=}';
   } else {
     $title = $pn;
   }
%>            <th><%= $title %></th>
% }
          </tr>
        </thead>
        <tbody></tbody>
      </table>
      </small>
    </div>
  </div>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { <%= $entry_id %> } from "<%%= $widget->import_uri('js/<%= $table_id %>.mjs') %>";

  let table;

  function <%= $table_id %>_init()
  {
    table = $("#<%%= $tableId %>").DataTable({
        stateSave: true,
        order: [1, 'asc'],
        paging: false,
        select: true,
        layout: {
          topStart: {
            buttons: [{
                className: 'btn-sm',
                name: 'reload',
                text: '{=!Reload!=}',
                enabled: true,
                action: function(e, dt, node, config) {
                  somi.properties.table("<%= $table_id %>").next();
                }
              },
    %% if ($page->user->roles->canWrite('<%= $schema->{ scope } %>')) {
              {
                className: 'btn-sm',
                name: 'add',
                text: '{=!Add!=}',
                enabled: true,
                action: function(e, dt, node, config) {
                  somi.home.goto('somi.widgets.config.<%= $table_id %>.add');
                }
              },
    %% }
              {
                className: 'btn-sm',
                name: 'view',
                text: '{=!View!=}',
                enabled: false,
                action: function(e, dt, node, config) {
                  let rows = table.rows({
                    selected: true
                  });
                  if (rows.count() > 0) {
                    somi.home.goto('somi.widgets.config.<%= $table_id %>.view', {
                      recid: rows.data()[0].id
                    });
                  }
                }
              },
    %% if ($page->user->roles->canWrite('<%= $schema->{ scope } %>')) {
              {
                className: 'btn-sm',
                name: 'edit',
                text: '{=!Edit!=}',
                enabled: false,
                action: function(e, dt, node, config) {
                  let rows = table.rows({
                    selected: true
                  });
                  if (rows.count() > 0) {
                    somi.home.goto('somi.widgets.config.<%= $table_id %>.modify', {
                      recid: rows.data()[0].id
                    });
                  }
                }
              },
              {
                className: 'btn-sm',
                name: 'remove',
                text: '{=!Remove!=}',
                enabled: false,
                action: function(e, dt, node, config) {
                  let rows = table.rows({
                    selected: true
                  });
                  if (rows.count() > 0) {
                    // заказываем удаление с подтверждением от пользователя
                    // ждем отчета о количестве удаленных записей
                    <%= $table_id %>_remove(rows.data()).then((removed) => {
                      if (removed > 0) {
                        // обновление произойдет автоматически по подписке
                      }
                    });
                  }
                }
              }
    %% }
            ]
          }
        },
        language: somi.locale.datatable,
        rowId: 'id',
        columns: [
          {
            width: '1%',
    %% if ($details_exists) {
            className: 'dt-control',
    %% }
            orderable: false,
            data: 'id',
    %% if ($details_exists) {
            render: function (data, type) { return ''; }
    %% } else {
            render: function (data, type) { return data; }
    %% }
          },
    % foreach my $pn (@$list) {
          {
            data: "rec['<%= $pn %>']",
            render: function (data, type, row, meta) {
              return row['view_<%= $pn %>'](somi.locale);
            }
          },
    % }
        ]
      });

      // управляем состоянием кнопок в зависимости от количества выбранных записей
      table.on('select deselect', function() {
        var selectedRows = table.rows({
          selected: true
        }).count();

        table.button('view:name').enable(selectedRows === 1);
        table.button('edit:name').enable(selectedRows === 1);
        table.button('remove:name').enable(selectedRows > 0);
      });
    %% if ($details_exists) {
      // функция отображения дополнительных данных о записи
      table.on('click', 'td.dt-control', function(e) {
        let tr = e.target.closest('tr');
        let row = table.row(tr);

        if (row.child.isShown()) {
          // This row is already open - close it
          row.child.hide();
        } else {
          // Open this row
          somi.renderWidget('<%%= $details_wid %>', { recid: row.data().id }).then(
              (row_details) => {
                  row.child(row_details).show();
              },
              (error) => {
                console.log(error);
              }
          );
        }
      });
    %% }
  }

  function printf(format, ...args) {
    return format.replace(/{(\d+)}/g, (match, number) => {
      return typeof args[number] !== 'undefined' ? args[number] : match
    })
  }

  const <%= $table_id %>_confirmationFields = [
<%
  my $confirmation = $schema->{ confirmation };
  foreach my $pn (@$confirmation) {
    my $title;

    if (exists($props->{ $pn }->{ title })) {
      $title = '{=!' . $props->{ $pn }->{ title } . '!=}';
    } else {
      $title = $pn;
    }
%>
    {
      title: "<%= $title %>",
      render: function (entry) {
        return entry['view_<%= $pn %>'](somi.locale);
      }
    },
% }
  ];

  /// функция удаления выбранных записей с подтверждением пользователем
  function <%= $table_id %>_remove(entries) {
    // обещаем сообщить вызывающему когда операция завершится
    return new Promise((resolve) => {
      somi.notification.show({
        titleIcon: 'exclamation-triangle',
        title: '{=!Confirm deletion!=}',
        btn1_text: '{=!Delete!=}',
        btn2_text: '{=!Cancel!=}',
        table: { columns: <%= $table_id %>_confirmationFields, data: entries }
      }).then((primary_pressed) => {
        // окно уведомления прислало результат обработки вопроса пользователем
        let removed = 0;
        if (primary_pressed) {
          // пользователь подтвердил действие, начинаем удаление записей
          for (let i = 0; i < entries.length; i++) {
            let r = somi.stash.get('<%%= $tableId %>').remove(entries[i].id);
            if (r) {
              removed = removed + 1;
            }
          }
        }
        // подтверждаем завершение операции, уведомляем о количестве удаленных записей
        resolve(removed);
      });
    });
  }

  {
    // этот класс нужен нам как основной источник данных для таблицы и актор проводящий удаление через API
    class SomiTableData {
      constructor(options) {
      }

      loadTableData(entries) {
        let rows_data = [];
        for (let i = 0; i < entries.length; i++) {
          rows_data.push(new <%= $entry_id %>(entries[i].id, entries[i].value));
        }
        table.clear().rows.add(rows_data).draw();
      }

      setTableRow(entry) {
        var row = table.row('#' + entry.id);
        if (row !== undefined) {
          // доступ до предыдущих данных (пока не используем нигде)
          var rowData = row.data();
          // формируем новые
          const newRowData = new <%= $entry_id %>(entry.id, entry.value);
          // устанавливаем и перерисовываем
          row.data(newRowData).invalidate().draw(false);
        }
      }

      updateTableRow(entry) {
        var row = table.row('#' + entry.id);
        if (row !== undefined) {
          // доступ до предыдущих данных
          var rowData = row.data();
          // обновляем запись используя новые поля
          rowData.update(entry.value);
          // перерисовываем
          row.invalidate().draw(false);
        }
      }

      init() {
        <%= $table_id %>_init();
        somi.properties.table("<%= $table_id %>").subscribe({
          onvalue: (data) => { this.loadTableData(data); },
          onset: (data) => { this.setTableRow(data); },
          onupdate: (data) => { this.updateTableRow(data); },
          onerror: (error) => { if (error.status === 401) somi.unauthorized(); }
        });
      }

      async remove(recid) {
        let status = true;
        try {
          await somi.properties.table("<%= $table_id %>").remove(recid);
        } catch (error) {
          let message = error.response["message"];
          if ("details" in error.response) {
            message += ". " + error.response["details"];
          }

          await somi.notification.show({
            titleIcon: 'exclamation-triangle',
            title: '{=!Removing error!=}',
            btn1_text: '{=!OK!=}',
            body: message
          }).then((resolved) => { if (error.status === 401) somi.unauthorized() });

          status = false;
        }
        return status;
      }
    }
    somi.stash.add('<%%= $tableId %>', new SomiTableData());
  }

</script>