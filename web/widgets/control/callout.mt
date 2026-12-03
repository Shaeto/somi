<%
  use SOMI::Widgets::Util;

  my ($page, $widget, $notice_md, $notice_style) = @_;
  return '' unless defined($notice_md) && length($notice_md);
  my $ctrl_id = $widget->id;
%>
<div id="<%= $ctrl_id %>" class="somi-callout somi-callout-<%== $notice_style // 'info' %>" ></div>
<script type="module">
  import { marked } from "marked";
  const notice_html = marked.parse(<%= SOMI::Widgets::Util::perl_to_js($notice_md) %>);
  document.getElementById("<%= $ctrl_id %>").innerHTML = marked.parse(notice_html);
</script>
