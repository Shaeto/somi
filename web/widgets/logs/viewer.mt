<%
  my ($page, $widget) = @_;

  my $baseId = $widget->id;

  my $severity = 'debug';
%>
<div class="row">
  <div class="col-sm-3">
    <h5 class="text-info-emphasis ps-3">{=!Log Viewer!=}</h5>
    {{somi.widgets.logs.list><%= $page->widgets->make_wparams( [ id => "$baseId.list" ] ) %>}}
  </div>
  <div class="col-sm-9">
    <div class="row mt-2">
      <form onsubmit="return false">
      <div class="input-group input-group-sm mb-3">
        <span class="input-group-text" id="<%= $baseId %>.search.severity-label">{=!Severity level!=}:</span>
        {{somi.widgets.control.log.filter.level><%= $page->widgets->make_wparams( [ id => "$baseId.search.severity", label_id => "$baseId.search.severity-label", selected => $severity ] ) %>}}
        <div id="<%= $baseId %>.search.time.list" class="dropdown ms-auto input-group-text">
          <button class="btn dropdown-toggle py-0" type="button" data-bs-toggle="dropdown" aria-expanded="false"><span class="small" id="<%= $baseId %>.search.time.desc">{=!Time!=}:</small></button>
          <ul class="dropdown-menu">
            <li><a class="dropdown-item small" data-somi-value="" href="#">{=!from beginning!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt1m/now" href="#">01 {=!min ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt5m/now" href="#">05 {=!mins ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt10m/now" href="#">10 {=!mins ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt15m/now" href="#">15 {=!mins ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt30m/now" href="#">30 {=!mins ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt1h/now" href="#">01 {=!hour ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt6h/now" href="#">06 {=!hours ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="pt12h/now" href="#">12 {=!hours ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="p1d/now" href="#">01 {=!day ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="p1w/now" href="#">01 {=!week ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="p1m/now" href="#">01 {=!month ago!=}</a></li>
            <li><a class="dropdown-item small" data-somi-value="p1y/now" href="#">01 {=!year ago!=}</a></li>
          </ul>
        </div>
        <input type="text" class="form-control-sm" id="<%= $baseId %>.search.time" aria-labeledby="<%= $baseId %>.search.time.desc" maxlength="128" placeholder="{=!Time (ISO 8601)!=}"/>
        <span class="input-group-text" id="<%= $baseId %>.search.text.label">{=!Expression!=}:</span>
        <input type="text" class="form-control-sm" id="<%= $baseId %>.search.text" aria-labeledby="<%= $baseId %>.search.text.label" placeholder="{=!Text or regular expression...!=}" maxlength="1024" />
        <button type="submit" id="<%= $baseId %>.search.go" class="btn btn-primary">{=!Search!!=}</button>
      </div>
      </form>
    </div>
    <div class="row">{{somi.widgets.logs.history><%= $page->widgets->make_wparams( [ id => "$baseId.history" ] ) %>}}</div>
  </div>
</div>
<script type="module">
  import { somi } from "#somi/somiweb.mjs";

  class LogViewerControl {
    #modules;

    constructor() {
    }

    init() {
      somi.controls.get("<%= $baseId %>.list").subscribe( { onvalue: (modules) => {
        this.#modules = modules;
        this.go();
      }});

      this.go();
    }

    go() {
      const level = document.getElementById("<%= $baseId %>.search.severity").value;
      const time = document.getElementById("<%= $baseId %>.search.time").value;
      const text = document.getElementById("<%= $baseId %>.search.text").value;

      const params = {};

      if (Array.isArray(this.#modules) && this.#modules.length)
        params.modules = [...this.#modules];
      if (level.length)
        params.severity = level;
      if (time.length)
        params.start_time = time;
      if (text.length)
        params.text = text;

      this.search(params);
    }

    search(params) {
      somi.controls.get("<%= $baseId %>.history").search(params);
    }
  }
  somi.controls.add('<%= $baseId %>', new LogViewerControl());

  window.addEventListener('DOMContentLoaded', () => {
    document.getElementById("<%= $baseId %>.search.time.list").querySelectorAll('[data-somi-value]')
      .forEach(toggle => {
        toggle.addEventListener('click', () => {
          const value = toggle.getAttribute('data-somi-value');
          document.getElementById("<%= $baseId %>.search.time").value = value;
        })
      });

    document.getElementById("<%= $baseId %>.search.go").addEventListener('click', () => {
      somi.controls.get("<%= $baseId %>").go();
    });
  });
</script>
