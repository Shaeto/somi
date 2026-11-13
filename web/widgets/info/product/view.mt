% my ($page, $widget, $info) = @_;
<div>
  <table class="table">
    <thead>
      <tr>
        <th scope="col" class="col-1">{=!Product information!=}</th>
        <th scope="col" class="col-2"></th>
      </tr>
    </thead>
    <tbody>
      <tr>
       <td>{=!Serial number:!=}</td>
       <td><%= $info->{ serialNumber } %></td>
      </tr>
      <tr>
       <td>{=!Hardware ID:!=}</td>
       <td><%= $info->{ hardwareId } %></td>
      </tr>
      <tr>
       <td>{=!Software version:!=}</td>
       <td><%= $info->{ version } %></td>
      </tr>
    </tbody>
  </table>
</div>
