# Statistics

## Metrices

| Name                               | Class                                 | Description                                                             |
| ---------------------------------- | ------------------------------------- | ----------------------------------------------------------------------- |
| Load average                       | SOMI::Metrics::System::LoadAvg      | Нагрузка за последние 60 секунд (100 * $last_1m_load) / $num_cpu_online |
| Memory usage                       | SOMI::Metrics::System::Memory       | Использование памяти 100 - int(100 * $MemAvailable / $MemTotal)         |
| Dicom queue size                   | SOMI::Metrics::ConfigScalar           | Количество заданий в очереди DICOM routing                              |
| HL7 queue size                     | SOMI::Metrics::Router::HL7QueueSize | Количество заданий в очереди HL7 routing                                |
| Dicom objects routed               | SOMI::Metrics::ConfigScalar           | Количество отправленных DICOM объектов                                  |
| Dicom studies routed               | SOMI::Metrics::ConfigScalar           | Количество отправленных DICOM исследований                              |
| Volume of dicom data routed        | SOMI::Metrics::ConfigScalar           | Объем отправленных DICOM данных                                         |
| Number of received dicom objects   | SOMI::Metrics::ConfigScalar           | Количество принятых DICOM объектов                                      |
| Number of received dicom studies   | SOMI::Metrics::ConfigScalar           | Количество принятых DICOM исследований                                  |
| Volume of dicom data received      | SOMI::Metrics::ConfigScalar           | Объем принятых DICOM данных                                             |
| Volume of hl7 data received        | SOMI::Metrics::ConfigScalar           | Объем принятых HL7 данных                                               |
| Number of received hl7 messages    | SOMI::Metrics::ConfigScalar           | Количество отправленных HL7 сообщений                                   |
| Number of priors studies requested | SOMI::Metrics::ConfigScalar           | Количество запрошенных priors исследований                              |
| Disks utilization                  | SOMI::Metrics::System::DiskUtil     | Использование дисковой подсистемы (нагрузка) для всех томов (0..100%)   |
