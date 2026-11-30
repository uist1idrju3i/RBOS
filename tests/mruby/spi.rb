bus = SPI.new
raise "SPI default setup" unless NativeFixture.spi_setup == 8_000_000
4.times do |mode|
  bus.setmode(frequency: 2_000_000, mode: mode, first_bit: SPI::LSB_FIRST)
  raise "SPI mode or bit order" unless NativeFixture.spi_setup == 16_000_001 + mode * 2
end
raise "SPI write result" unless bus.write(0, [1, 2], "\xff").nil?
raise "SPI write bytes" unless NativeFixture.spi_tx == "\x00\x01\x02\xff"
raise "SPI read zero output" unless bus.read(2) == "\x80\x80" && NativeFixture.spi_tx == ""
raise "SPI full-duplex transfer" unless bus.transfer([0, 255], 2) == "\x80\x7f\x80\x80" &&
                                       NativeFixture.spi_tx == "\x00\xff"
before = NativeFixture.backend_calls
raise "SPI empty result" unless bus.write.nil? && bus.read(0) == "" && bus.transfer("") == ""
raise "SPI empty operation reached backend" unless NativeFixture.backend_calls == before
[2, 4].each do |flag|
  NativeFixture.spi_control(flag)
  begin
    bus.transfer("x")
    raise "SPI driver error missing"
  rescue RuntimeError => error
    raise unless error.message == "Driver failure"
  end
end
bus.close
puts "PASS: SPI full duplex, zero output and driver errors"

$spi_worker_start = true
deadline = Clock.monotonic_ms + 250
until $spi_worker_owner
  raise "SPI worker did not get bus" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
raise "SPI bus was not open and idle" unless NativeFixture.spi_open && !NativeFixture.spi_transfer_active
before = NativeFixture.backend_calls
[:write, :read, :transfer].each do |operation|
  begin
    case operation
    when :write then $spi_worker_owner.write("x")
    when :read then $spi_worker_owner.read(1)
    when :transfer then $spi_worker_owner.transfer("x")
    end
    raise "SPI #{operation} allowed from non-owner"
  rescue RuntimeError => error
    raise unless error.message == "Device busy"
  end
end
raise "SPI non-owner reached backend" unless NativeFixture.backend_calls == before

NativeFixture.spi_control(1)
$spi_worker_transfer = true
deadline = Clock.monotonic_ms + 250
until NativeFixture.spi_transfer_active
  raise "SPI worker did not start a transfer" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
raise "SPI bus closed before cancellation" unless NativeFixture.spi_open
Task.get("spi-owner").terminate
deadline = Clock.monotonic_ms + 250
while NativeFixture.spi_open
  raise "SPI cancellation did not close the bus" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
raise "SPI transfer stayed active after cancellation" if NativeFixture.spi_transfer_active
NativeFixture.spi_control(0)
bus = SPI.new
raise "SPI after cancellation" unless bus.read(1) == "\x80"
NativeFixture.spi_control(1)
begin
  bus.read(1)
  raise "SPI timeout missing"
rescue RuntimeError => error
  raise unless error.message == "Device timeout"
end
NativeFixture.spi_control(0)
SPI.new.close
puts "PASS: SPI ownership, cancellation and timeout"
