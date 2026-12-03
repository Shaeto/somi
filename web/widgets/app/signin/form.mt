<%
  my ($page, $widget, $serial, $version, $message, $login_target) = @_;
  my $locale = $page->locale;
  $page->res->cookies({ name => 'SomiSigninLocale', value => $locale, secure => 1 });
%>
<style>
html,
body {
  height: 100%;
}

.form-signin {
  max-width: 330px;
  padding: 1rem;
}

.form-signin .form-floating:focus-within {
  z-index: 2;
}

.form-signin input[type="username"] {
  margin-bottom: -1px;
  border-bottom-right-radius: 0;
  border-bottom-left-radius: 0;
}

.form-signin input[type="password"] {
  margin-bottom: 10px;
  border-top-left-radius: 0;
  border-top-right-radius: 0;
}
</style>
<body class="d-flex align-items-center py-4 bg-body-tertiary">
  <main class="form-signin w-100 m-auto">
   <div class="bg-body border rounded-3 p-3">
    <form id="somi-signin-form" method="post">
      <div class="d-flex mb-3">
        <div class="p-2">
          <h4 class="fw-normal text-light-emphasis">{=!Sign In!=}</h4>
        </div>
        <div class="dropdown ms-auto p-2">
          <button id="somi-locale" class="btn dropdown-toggle py-0" type="button" data-bs-toggle="dropdown" aria-expanded="false"></button>
          <input type="hidden" id="locale" name="locale" value="">
          <ul class="dropdown-menu">
            <li><a class="dropdown-item" data-somi-locale-value="ru_RU" href="#" aria-pressed="true">Русский</a></li>
            <li><a class="dropdown-item" data-somi-locale-value="en_EN" href="#">English</a></li>
          </ul>
        </div>
      </div>
      <div class="form-floating">
        <input
          type="username"
          class="form-control"
          id="credential_0"
          name="credential_0"
          value="<%== $widget->wparams->param('username') // $page->req->param('credential_0') // '' %>"
          aria-describedby="usernameHelp"
          autofocus
        />
        <label for="credential_0">{=!User name!=}</label>
      </div>
      <div class="form-floating">
        <input
          type="password"
          class="form-control"
          id="credential_1"
          name="credential_1"
        />
        <label for="credential_1">{=!Password!=}</label>
      </div>
      <button type="submit" class="mt-3 btn btn-primary w-100 py-2" name="signin" value="go!">
        {=!Sign in!=}
      </button>

      <div class="text-left">
% if (defined($message) && length($message)) {
        <div class="alert alert-danger mt-3" role="alert"><%= $message %></div>
% }
        <p class="mt-2 text-body-secondary"><%= "s.$serial, v.$version" %></p>
        <p class="mt-2 mb-3 text-body-secondary">{=!SOMI!=}</p>
      </div>
      <input type="hidden" name="login_target" value="<%== $login_target %>">
    </form>
   </div>
  {{somi.widgets.control.callout><%%= $page->widgets->make_wparams([ id => 'login', style => 'info' ]) %>}}
  </main>
  {{somi.widgets.style.colormodes>}}
</body>
<script>
  function showActiveLocale(locale) {
    const localeInput = document.querySelector('#locale');
    const localeSwitcher = document.querySelector('#somi-locale');

    if (!localeSwitcher || !localeInput) {
      return;
    }

    localeInput.value = locale;

    document.querySelectorAll('[data-somi-locale-value]').forEach(element => {
      if (element.getAttribute('data-somi-locale-value') === locale) {
        localeSwitcher.innerHTML = element.innerHTML;
      }
    });
  }

  function applySelectedLocale(locale) {
    const form = document.querySelector('#somi-signin-form');
    if (form) {
      form.submit();
    }
  }

  window.addEventListener('DOMContentLoaded', () => {
    showActiveLocale("<%== $locale %>");

    document.querySelectorAll('[data-somi-locale-value]')
      .forEach(toggle => {
        toggle.addEventListener('click', () => {
          const locale = toggle.getAttribute('data-somi-locale-value');
          showActiveLocale(locale);
          applySelectedLocale(locale);
        })
      });
  });
</script>
