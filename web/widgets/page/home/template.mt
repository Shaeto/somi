% my ($page, $widget, $active_widget_id, $active_widget_params) = @_;
<style>
html,
body {
  height: 100%;
}
</style>
<body class="d-flex flex-column h-100">
  {{somi.widgets.page.home.header>}}
  <main class="flex-shrink-0">
    <div class="container">
      <div class="row mt-3">
        <div class="col text-center">
          <h1>{=!<%= $page->widgets->title($active_widget_id) %>!=}</h1>
        </div>
      </div>
      <div class="row g-0">
        <div class="col">
{{<%= $active_widget_id %>><%= $active_widget_params %>}}
        </div>
      </div>
    </div>
  </main>
  {{somi.widgets.page.home.footer>}}

  <!-- инициализируем окно для уведомлений пользователя -->
  {{somi.widgets.window.notification>}}
</body>

<script type="module">

import { somi } from "#somi/somiweb.mjs";
import { SomiHomePage } from "<%= $widget->import_uri('js/site.mjs') %>";

somi.home = new SomiHomePage(somi);

// этот код инициализирует библиотеку Popper
/*
addEventListener("DOMContentLoaded", () => {
  const tooltipTriggerList = document.querySelectorAll('[data-bs-toggle="tooltip"]')
  const tooltipList = [...tooltipTriggerList].map(tooltipTriggerEl => new bootstrap.Tooltip(tooltipTriggerEl))
});
*/
</script>
