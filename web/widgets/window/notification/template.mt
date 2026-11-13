% my ($page, $widget) = @_;
<div class="modal fade" id="somi-widgets-window-notification" tabindex="-1" aria-labelledby="modalNotificationWindowTitle" style="display: none;" aria-hidden="true">
  <div class="modal-dialog modal-lg modal-dialog-scrollable modal-dialog-centered">
    <div class="modal-content">
      <div class="modal-header">
        <svg xmlns="http://www.w3.org/2000/svg" class="me-1" width="32" height="32" fill="red">
          <use href="" id="modalNotificationWindowIcon" width="32" height="32"></use>
        </svg>
        <h1 class="modal-title fs-5" id="modalNotificationWindowTitle">Modal title</h1>
        <button type="button" class="btn-close" data-bs-dismiss="modal" aria-label="{=!Close!=}"></button>
      </div>
      <div class="modal-body">
        <p>Woo-hoo, you're reading this text in a modal!</p>
      </div>
      <div class="modal-footer">
        <button type="button" class="btn btn-secondary" data-bs-dismiss="modal">{=!No!=}</button>
        <button type="button" class="btn btn-primary" data-bs-dismiss="modal">{=!Yes!=}</button>
      </div>
    </div>
  </div>
</div>
<script type="module">

import { somi } from "#somi/somiweb.mjs";
import { SomiNotificationInterface } from "<%= $widget->import_uri('js/notification.mjs') %>";

somi.notification = new SomiNotificationInterface("somi-widgets-window-notification");

// это нужно чтобы класс получил вызов init(..)
somi.controls.add("somi.widgets.window.notification", somi.notification);
</script>
