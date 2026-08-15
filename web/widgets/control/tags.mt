<%
  my ($page, $widget) = @_;

  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $readonly = $widget->readonly ? 1 : 0;

  my $consts = '';
  $consts .= ' disabled' if $readonly;
  $consts .= ' required' if $widget->wparams->param('required');
%>
<div class="input-group mb-3">
  <input type="text" class="form-control" id="<%= $ctrl_id %>.input" aria-label="<%== $ctrl_label %>"<%= $consts %>>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";

  const ctrl_id = "<%= $ctrl_id %>";

  // управляющий класс
  class Controller extends SomiUIControl {
    constructor(options) {
      super(options);
    }

    init() {
      if (!super.init())
        return false;

      if (!this.is_readonly()) {
        const input_ctrl = document.getElementById(ctrl_id + ".input");
        input_ctrl.addEventListener("input", (event) => {
            this.input = event.target.value;
          });
      }

      return true;
    }

    load(data) {
      this.next(data);
      this.#show_tags();
    }

    set input(inputString) {
      let tags = {};

      const fetchWord = (inputString) => {
        let str = inputString.trimStart();
        let res = { str: "", word: "" };
        if (!str.length)
            return res;
        if (str[0] === "\"") {
          let i = 1;
          for (; i < str.length; i++) {
            if (str[i] === "\"") {
              i++;
              break;
            }
          }
          res.word = str.substr(1, i-2);
          res.str = str.substr(i);
          return res;
        }

        let i = 0;
        for (; i < str.length; i++) {
          if (str[i] === " " || str[i] === "=") {
            break;
          }
        }
        res.word = str.substr(0, i);
        res.str = str.substr(i);
        return res;
      }

      let tres = fetchWord(inputString);
      while (tres.word.length) {
        let tag = tres.word;
        let value = "";
        inputString = tres.str;

        if (inputString.length && inputString[0] === "=") {
          const vres = fetchWord(inputString.substring(1));
          inputString = vres.str;
          value = vres.word;
        }

        if (!(tag in tags)) {
          tags[tag] = [];
        }
        if (value.length) {
          tags[tag].push(value);
        }

        tres = fetchWord(inputString);
      }
      this.next(tags);
    }

    #show_tags() {
      let s = "";
      const tags = this.value;
      for (const tag of Object.keys(tags).toSorted()) {
        const tag_name = tag.includes(" ") ? ("\"" + tag + "\"") : tag;
        if (tags[tag].length === 0) {
          if (s.length)
            s += " ";
          s += tag_name;
          continue;
        }
        for (const value of tags[tag].toSorted()) {
          if (s.length)
            s += " ";
          let value_name = value.replace(/['"]/g, '\\$&');
          if (value_name.includes(" "))
            value_name = "\"" + value_name + "\"";
          s += tag_name + "=" + value_name;
        }
      }
      const input_ctrl = document.getElementById(ctrl_id + ".input");
      input_ctrl.value = s;
    }

    checkValidity() {
      const ids = [ 'input' ];
      for (const id of ids) {
        const elem = document.getElementById(ctrl_id + "." + id);
        if (!elem.checkValidity())
          return false;
      }
      return true;
    }

    focus() {
      const ids = [ 'input' ];
      for (const id of ids) {
        const elem = document.getElementById(ctrl_id + "." + id);
        if (!elem.checkValidity()) {
          elem.focus();
          return this;
        }
      }
      const elem = document.getElementById(ctrl_id + ".input");
      elem.focus();
      return this;
    }
  }

  const controller = new Controller({ readonly: <%= $readonly %> });

  somi.controls.add(ctrl_id, controller);
</script>
