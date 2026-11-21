% use SOMI::Utils::Units;
% my ($page, $widget, $info) = @_;
<div>
  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!Storages!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td><%= $info->{ storageNumber } %></td>
      </tr>
    </tbody>
  </table>

  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!DICOM services!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td><%= $info->{ aeLocalNumber } %></td>
      </tr>
    </tbody>
  </table>

  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!DICOM routes!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Number:!=}</td>
       <td><%= $info->{ routeNumber } %></td>
      </tr>
      <tr>
       <td>{=!Studies routed!=}:</td>
       <td><%= $info->{ routeStudiesRouted } %></td>
      </tr>
      <tr>
       <td>{=!Objects routed!=}:</td>
       <td><%= $info->{ routeObjectsRouted } %></td>
      </tr>
      <tr>
       <td>{=!Data routed!=}:</td>
       <td><%= SOMI::Utils::Units::formatSize($info->{ routeBytesRouted }, $page->locale_messages) %></td>
      </tr>
      <tr>
       <td>{=!Transfer time!=}:</td>
       <td><%= SOMI::Utils::Units::formatTime($info->{ routeTransferTime }, $page->locale_messages) %></td>
      </tr>
    </tbody>
  </table>
</div>
