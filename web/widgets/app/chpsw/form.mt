% my ($page, $widget, $message) = @_;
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

.form-signin input[id="newpassword"] {
  margin-bottom: -1px;
  border-bottom-right-radius: 0;
  border-bottom-left-radius: 0;
}

.form-signin input[id="confirmpassword"] {
  margin-bottom: 10px;
  border-top-left-radius: 0;
  border-top-right-radius: 0;
}
</style>
{{somi.widgets.app.init>}}
<body class="d-flex align-items-center py-4 bg-body-tertiary">
  <main class="form-signin w-100 m-auto">
    <div class="py-2 text-center">
      <h1 class="h3">{=!Change password!=}</h1>
    </div>
    <form method="post">
      <input type="hidden" name="state" value="change">
      <div class="form-floating">
        <input
          type="password"
          class="form-control"
          id="newpassword"
          name="newpassword"
          aria-describedby="newpasswordHelp"
          autofocus
        />
        <label for="newpassword">{=!New password!=}</label>
      </div>
      <div class="form-floating">
        <input
          type="password"
          class="form-control"
          id="confirmpassword"
          name="confirmpassword"
        />
        <label for="confirmpassword">{=!Confirm password!=}</label>
      </div>
      <button type="submit" class="mt-3 btn btn-primary w-100 py-2">
        {=!Save!=}
      </button>
      <button type="button" class="mt-3 btn btn-secondary w-100 py-2" onclick="somi.logout()">
        {=!Cancel!=}
      </button>
      <div class="text-left">
% if (defined($message) && length($message)) {
        <div class="alert alert-danger mt-3" role="alert"><%= $message %></div>
% }
      </div>
    </form>
  </main>
  {{somi.widgets.style.colormodes>}}
</body>
