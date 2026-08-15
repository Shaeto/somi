<%
# шаблон отрисовки списка источников журналов событий
  use SOMI::Utils::Units;

  my ($page, $widget) = @_;

  my $baseId = $widget->id;
%>
<table id="<%= $baseId %>-table" class="table table-striped small" style="width: 100%">
  <thead>
    <tr>
      <th>{=!Name!=}</th>
      <th>{=!Upd!=}</th>
      <th>{=!Size!=}</th>
    </tr>
  </thead>
  <tfoot>
    <tr>
      <th colspan="2" style="text-align:right">{=!Total:!=}</th>
      <th></th>
    </tr>
  </tfoot>
  <tbody></tbody>
</table>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
  import { SomiViewType, SomiViewUnit } from "#somi/view.mjs";

  let table;

  function table_init()
  {
    table = $(document.getElementById("<%= $baseId %>-table")).DataTable({
      stateSave: true,
      order: [1, 'asc'],
      paging: false,
      select: {
        info: false
      },
      searching: false,
      language: somi.locale.datatable,
      rowId: 'name',
      columns: [
        { data: "name" },
        { data: "mage",
          render: function (data, type, row, meta) {
            if ( type === 'sort' || type === 'type' ) {
              if (data === '-') {
                return 0;
              } else {
                return data;
              }
            }
            return SomiViewUnit.age(data, somi.locale);
          }
        },
        { data: "size",
          render: function (data, type, row, meta) {
            if ( type === 'sort' || type === 'type' ) {
              if (data === '-') {
                return 0;
              } else {
                return data;
              }
            }
            return SomiViewUnit.datasize(data, somi.locale);
          }
        },
      ],
      footerCallback: function (row, data, start, end, display) {
          let api = this.api();
 
          let total = api
              .column(2)
              .data()
              .reduce((a, b) => a + b, 0);
 
          api.column(2).footer().innerHTML = SomiViewUnit.datasize(total, somi.locale);
      }
    });

    let timeout;

    table.on('select', function (e, dt, type, indexes) {
      if (type === 'row') {
          clearTimeout( timeout );

          let modules = [];
          const data = table.rows({ selected: true }).data();
          if (data !== undefined) {
            for (const d of data.toArray()) {
              modules.push(d.name);
            }
          }
          control.onSelect(modules);
      }
    });

    table.on('deselect', function (e, dt, type, indexes) {
      if (type === 'row') {
        timeout = setTimeout( function () {
          let modules = [];
          const data = table.rows({ selected: true }).data();
          if (data !== undefined) {
            for (const d of data.toArray()) {
              modules.push(d.name);
            }
          }
          control.onSelect(modules);
        } );
      }
    });
  }

  // управляющий класс таблицы
  class TableControl extends SomiUIControl {
    constructor() {
      super();
    }

    loadTableData(value) {
      table.clear().rows.add(value).draw();
    }

    init() {
      table_init();
      somi.controllers.call('somi.widgets.logs.list').subscribe({ onvalue: (data) => { this.loadTableData(data) } });
    }

    onSelect(modules) {
      this.next(modules);
    }
  }

  let control = new TableControl();
  somi.controls.add('<%= $baseId %>', control);
</script>
