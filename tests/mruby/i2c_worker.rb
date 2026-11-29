sleep_ms(1) until $i2c_worker_start
Task.get.name = "i2c-owner"
$i2c_worker_owner = I2C.new
$i2c_worker_owner.read(0x50, 1)
