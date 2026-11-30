sleep_ms(1) until $spi_worker_start
Task.get.name = "spi-owner"
$spi_worker_owner = SPI.new
$spi_worker_owner.read(1)
