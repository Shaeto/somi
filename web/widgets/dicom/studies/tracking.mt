<%
  my ($page, $widget) = @_;

  my $baseId = $widget->id;
  my $StudyInstanceUID = $widget->wparams->param('StudyInstanceUID');
  my $storage = $widget->wparams->param('storage');
  my $tracking_ctrl_id = $baseId;

  sub text_detail {
    my $id = shift;
    my $title = shift;
    return qq|<div class="row mb-1">
  <label for="$id" class="col-sm-2 col-form-label bg-body-tertiary">$title</label>
  <div class="col-sm-10">
    <div class="input-group input-group-sm">
      <input type="text" class="form-control" id="$id" value="" disabled>
      <button class="btn btn-outline-secondary" type="button" data-somi-copy="$id">
        <svg class="bi"><title>{=!Copy to clipboard!=}</title><use href="#copy" width="100%" height="100%"></use></svg>
      </button>
    </div>
  </div>
</div>|;
  }
%>
<div class="container" id="<%= $tracking_ctrl_id %>">
<div class="row mb-1"><div class="col-sm"><p class="fw-semibold">{=!Study general information!=}</p></div></div>
<%= text_detail("$tracking_ctrl_id-details-storage-name", '{=!Storage Name!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-uid", '{=!Study UID!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-id", '{=!Study ID!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-accnum", '{=!Accession Number!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-routed", '{=!Routed!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-onhold", '{=!On Hold!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-completed", '{=!Completeness!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-created", '{=!Created!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-modified", '{=!Modified!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-numseries", '{=!Number of Series!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-numobjects", '{=!Number of Objects!=}') %>
<%= text_detail("$tracking_ctrl_id-details-study-size", '{=!Size!=}') %>
<div class="row mb-1"><div class="col-sm"><p class="fw-semibold pt-3">{=!Data Sources!=}</p></div></div>
<div class="row mb-1">
  <div class="col-sm">
    <small><table id="<%= $tracking_ctrl_id %>-details-sources" class="table table-striped" style="width:100%"></table></small>
  </div>
</div>
<div class="row mb-1"><div class="col-sm"><p class="fw-semibold pt-3">{=!Received Objects!=}</p></div></div>
<div class="row mb-1">
  <div class="col-sm">
    <small><table id="<%= $tracking_ctrl_id %>-details-objects" class="table table-striped" style="width:100%"></table></small>
  </div>
</div>
<div class="row mb-1"><div class="col-sm"><p class="fw-semibold pt-3">{=!Data rate graph!=}</p></div></div>
<div class="row mb-1">
  <div class="col-sm" id="<%= $tracking_ctrl_id %>-chart-transfer-container">
  </div>
</div>
<div class="row mb-1"><div class="col-sm"><p class="fw-semibold pt-3">{=!Connections!=}</p></div></div>
<div class="row mb-1">
  <div class="col-sm">
    <small><table id="<%= $tracking_ctrl_id %>-details-connections" class="table table-striped" style="width:100%"></table></small>
  </div>
</div>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";
  import { SomiUIUtil } from "#somi/ui/util.mjs";
  import { SomiStudyTrackingInfo } from "<%= $widget->import_uri('js/tracking.mjs') %>";

  // создаем визуальный элемент связанный с DOM
  // он же по совместительству является источником данных
  // gcid задаём чтобы наш сборщик мусора сработал когда связанный элемент исчезнет из DOM
  // это важно так как шаблон применяется для табличных данных с возможностью постраничного вывода
  const ctrl = new SomiStudyTrackingInfo("<%= $tracking_ctrl_id %>",
      "<%== $storage %>",
      "<%== $StudyInstanceUID %>",
      { gcid: "<%= $tracking_ctrl_id %>" });

  ctrl.subscribe({
    oninit: (id, ctrl) => {
      // после визуальной инициализации заказываем данные
      ctrl.next()
    },
    onvalue: (tracking) => {
      // заказанные данные поступают сюда
      // пока они нам не нужны, логика их обработки в классе SomiStudyTrackingInfo
      // но если вдруг...
    },
  });

  somi.controls.add("<%= $baseId %>", ctrl, { gcid: "<%= $tracking_ctrl_id %>" });
  SomiUIUtil.init_copy_buttons("<%= $tracking_ctrl_id %>");
</script>
