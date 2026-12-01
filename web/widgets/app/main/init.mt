% my ($page, $widget) = @_;
<script type="module">

import { somi } from "#somi/somiweb.mjs";
import { SomiUIUtil } from "#somi/ui/util.mjs";

// таким образом пытаемся объявить экземпляр приложения доступным для всех типом скрипта
// возможно не совместимо
globalThis.somi = somi;
globalThis.SomiUIUtil = SomiUIUtil;

addEventListener("DOMContentLoaded", () => {
  // дожидаемся загрузки ресурсов интернационализации
  somi.locale.load('<%= $page->locale %>').then(() => {
    // инициализируем приложение
    somi.init();
  });
});
</script>
