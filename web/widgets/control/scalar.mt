<%
  my ($page, $widget, $scalar) = @_;
  my $ctrl_id = $widget->id;
  my $scalar_name = $widget->wparams->param('name') // 'testScalar';
  my $units = $widget->wparams->param('units') // '';
%>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
  import { SomiViewUnit } from "#somi/view.mjs";

  const ctrl_id = "<%= $ctrl_id %>";

  // управляющий класс
  class Controller extends SomiUIControl {
    #value = 0.0;

    constructor(options) {
      super(options);
    }

    init() {
      if (!super.init())
        return false;

      somi.properties.scalar("<%= $scalar_name %>").subscribe({
        onvalue: (value) => {
          this.load(value);
        },
        onset: (data) => {
          this.load(data.value);
        },
        onupdate: (data) => {
          this.load(data.value);
        },
      });
      return true;
    }

    load(value) {
      this.#value = Number(value);
      this.next(this.#value);
      this.#show_value();
    }

    #show_value() {
      const ctrl = document.getElementById(ctrl_id);
<%
    if ($units eq 'bytes') {
%>
      ctrl.value = SomiViewUnit.datasize(this.#value, somi.locale);
<%
    } else {
%>
      ctrl.value = this.#value.toFixed(1);
<%
    }
%>
    }
  }

  const controller = new Controller();
  somi.controls.add(ctrl_id, controller);
</script>
<output id="<%= $ctrl_id %>"></output>