% use genutils;
% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  # инициализируем инструменты
  my $gt = genutils->new;

  # в данном шаблоне нас интересует только одна схема
  my $scalars_schema = $schemas->[0];

  # берем список скаляров
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

  # список требуемых заголовков
  my %includes;

  # проходим свойства и, в зависимости от их типов, дополняем список заголовков
  foreach my $sn (@scalar_names) {
    my $scalar = $scalars->{$sn};
    next if $scalar->{ hide };

    my $ext_class = $scalar->{ 'class' } // '';

    if ($ext_class eq 'somi::props::Dicom::SyntaxConfiguration') {
      $includes{'somi/properties/dicom/json_syntaxconf.h'} = 2;
      next;
    }
  }

%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include "somi/global_logfactory.h"
#include "somi/utils/strutil.h"
#include "somi/api/consts.h"
#include "somi/api/utils.h"
#include "somi/api/scalars.h"
#include "somi/properties/json_scalars.h"
% foreach my $header (sort { my $c = $includes{$a} <=> $includes{$b}; return ($c == 0) ? ($a cmp $b) : $c } keys %includes) {
%   if ($includes{$header} == 1) {
#include <<%= $header %>>
%   } else {
#include "<%= $header %>"
%   }
% }

namespace somi
{
namespace api
{

<% foreach my $sn (@scalar_names) {
   my $scalar = $scalars->{$sn};
   next if $scalar->{ hide };
   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $scalar );
   my $scope = $scalar->{ 'scope' } // '';
   my $ext_class = $scalar->{ 'class' } // '';
   my $scalar_class_name = ucfirst($sn) . 'Scalar';
   my $storage_class_name = $ext_class ? $ext_class : "somi::props::" . ucfirst($sn) . 'Prop';
   my $property_name = "somi::props::" . ucfirst($sn) . 'Prop';
%>

// cppcheck-suppress constParameterReference
<%= $scalar_class_name %>REST::<%= $scalar_class_name %>REST(somi::props::<%= $scalar_class_name %> & <%= $sn %>)
: scopes_(std::vector<somi::access::Scope>{ somi::access::Scope("<%= $scope %>"sv), somi::access::Scope("somi:property:<%= $sn %>"sv) })
, <%= $sn %>_(<%= $sn %>)
{
}

<%= $scalar_class_name %>REST::~<%= $scalar_class_name %>REST()
{
}

void <%= $scalar_class_name %>REST::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool <%= $scalar_class_name %>REST::reportError(somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("<%= $scalar_class_name %> API error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

% if ($readAllowed) {
bool <%= $scalar_class_name %>REST::waGet(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value r = somi::props::to_json(<%= $sn %>_);
    rsp.status_code(200);
    return rsp.replyJson(r);
}
% }

% if ($writeAllowed) {
bool <%= $scalar_class_name %>REST::waPut(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value req_json;

    try
    {
        req_json = req.json();
    }
    catch (const std::exception& e)
    {
        return reportError(rsp, 400, "Failed to parse JSON data");
    }

    if (!req_json.isObject())
        return reportError(rsp, 400, "scalar node has invalid type");

    try {
        OFCondition cond = <%= $sn %>_.setMeta([&credential, &req_json](<%= $property_name %>& ss, somi::props::ScalarMeta& m) {
              <%= $property_name %> s;
% if ($ext_class) {
              OFCondition cond_ = somi::props::from_json(req_json["value"], s, false);
% } else {
              OFCondition cond_ = somi::props::from_json(req_json["value"], s, false);
% }
              if (cond_.bad())
                  throw std::invalid_argument(std::string("scalar value : ") + cond_.text());
              ss = s;
              m.update_date = std::time(nullptr);
              m.updater = credential.get_auth_name();
        });

        if (cond.bad()) {
            return reportError(rsp, 400, cond.text());
        }
    } catch (const std::exception & e) {
        return reportError(rsp, 400, e.what());
    }

    Json::Value reply_json = somi::props::to_json(<%= $sn %>_);

    rsp.status_code(200);

    somi::web::HTTPRequestHandler::audit(credential, req, "<%= $sn %>", Json::nullValue, reply_json["value"]);

    return rsp.replyJson(reply_json);
}
% }
% }

}
}