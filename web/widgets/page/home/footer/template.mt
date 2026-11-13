% my ($page, $widget) = @_;
<footer class="footer mt-auto bg-light text-muted py-2 small">
  <div class="container d-flex">
    <div class="small text-body-secondary">
{{somi.widgets.product.sn>}}
<span class="mx-2" aria-hidden="true">•</span>
{{somi.widgets.product.version>}}
<span class="mx-2" aria-hidden="true">•</span>
<svg class="bi" width="1em" height="1em" fill="currentColor" aria-hidden="true"><use href="#cpu"></use></svg>
<span class="visually-hidden">{=!CPU Load:!=}</span>
{{somi.widgets.metrics.cpu_proc_load>}}/
{{somi.widgets.metrics.cpu_load>}}%
<span class="mx-2" aria-hidden="true">•</span>
<svg class="bi" width="1em" height="1em" fill="currentColor" aria-hidden="true"><use href="#memory"></use></svg>
<span class="visually-hidden">{=!Memory Usage:!=}</span>
{{somi.widgets.metrics.mem_proc_usage>}}
    </div>
  </div>
</footer>
