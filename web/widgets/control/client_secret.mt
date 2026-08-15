<%
  my ($page, $widget, $value) = @_;
  my $ctrl_label = $widget->wparams->param('label') // '';
  my $ctrl_id = $widget->id;
  my $consts = '';

  my ($min, $max) = ($widget->wparams->param('min'), $widget->wparams->param('max'));
  if (defined($min) || defined($max)) {
    $consts .= " min=\"$min\"" if defined($min);
    $consts .= " max=\"$max\"" if defined($max);
  } else {
    my ($minlength, $maxlength) = ($widget->wparams->param('minlength'), $widget->wparams->param('maxlength'));
    if (defined($minlength) || defined($maxlength)) {
      $consts .= " minlength=\"$minlength\"" if defined($minlength);
      $consts .= " maxlength=\"$maxlength\"" if defined($maxlength);
    }
  }
  my $pattern = $widget->wparams->param('pattern');
  $consts .= " pattern=\"$pattern\"" if defined($pattern);
  $consts .= ' disabled' if $widget->readonly;
  $consts .= ' required' if $widget->wparams->param('required');
%>
<div class="input-group">
  <button class="btn btn-primary py-0" id="<%= $ctrl_id %>.btn.generate" type="button"<%= $widget->readonly ? ' disabled' : '' %>>{=!Generate!=}</button>
  <button class="btn btn-secondary py-0" id="<%= $ctrl_id %>.btn.copy" type="button"<%= $widget->readonly ? ' disabled' : '' %>>{=!Copy!=}</button>
  <input type="text" class="form-control" spellcheck="false" value="<%== $value %>" <%= $widget->html_attrs %> aria-label="<%== $ctrl_label %>"<%= $consts %>>
</div>
<script type="module">
  function generate() {
    let ret = "";
    for (let i = 0; i < 8; i++) {
      const newrand = Math.floor(Math.random() * 4026531840) + 268435456; 
      ret += newrand.toString(16);
    }
    return ret;
  }

  function convert(id) {
    const charString = [...Array(26)].map((_, i) => String.fromCharCode(i + 97)).join('')
      + [...Array(10)].map((_, i) => String.fromCharCode(i + 48)).join('')
      + [...Array(26)].map((_, i) => String.fromCharCode(i + 65)).join('');

    let ret = "";
    for (let j = 0; j < 22; j++) {
      for (let i = 0; i < 64; i++) {
        const code = id[i].charCodeAt() + id[(i + 1) % 64].charCodeAt();
        ret += charString.at(code % charString.length);
      }
      id = ret;
      ret = "";
    }
    return id;
  }

  window.addEventListener('DOMContentLoaded', () => {
    document.getElementById("<%= $ctrl_id %>.btn.generate").addEventListener('click', () => {
      const secretInput = document.getElementById('<%= $ctrl_id %>');

      if (secretInput) {
        const secret = generate();
        secretInput.value = convert(secret);
      }
    });

    document.getElementById("<%= $ctrl_id %>.btn.copy").addEventListener('click', () => {
      const secretInput = document.getElementById('<%= $ctrl_id %>');

      if (secretInput && secretInput.value.length) {
        secretInput.select();
        secretInput.setSelectionRange(0, 99999); // For mobile devices

        navigator.clipboard.writeText(secretInput.value)
          .then(() => {
            alert(somi.locale.gettext('Secret copied to clipboard'));
          })
          .catch(err => {
            console.error('Failed to copy text: ', err);
          });
      }
    });
  });
</script>
