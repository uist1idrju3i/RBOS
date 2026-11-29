def uart_error(klass, message = nil)
  begin
    yield
  rescue klass => error
    raise if message && error.message != message
    return
  end
  raise 'UART accepted a rejected operation'
end

before = NativeFixture.backend_calls
uart_error(ArgumentError) { UART.new(30, baudrate: 9600, baud: 9600) }
uart_error(ArgumentError) { UART.new(30, flow_control: :none) }
uart_error(RangeError) { UART.new(21) }
uart_error(RangeError) { UART.new(30, baudrate: 12345) }
raise 'UART invalid settings reached backend' unless NativeFixture.backend_calls == before

uart = UART.new
raise 'UART wrong default speed' unless NativeFixture.uart_baud == 9600
uart_error(RuntimeError, 'Device busy') { UART.new(30) }
raise 'UART empty read' unless uart.read_nonblock(256) == '' && uart.read(0) == ''
raise 'UART empty write' unless uart.write('') == 0
NativeFixture.uart_control(1, 0)
payload = "a\x00\xFF"
raise 'UART wrong TX length' unless uart.write(payload) == 3
payload[0] = 'x'
raise 'UART TX exceeded one slot' unless uart.write('other') == 0 && uart.bytes_available == 0
$uart_unblock = true
uart.flush
raise 'UART loopback did not preserve bytes' unless uart.read(3) == "a\x00\xFF"
raise 'UART flush did not yield' unless $uart_unblocked
raise 'UART wrong partial TX length' unless uart.write('z' * 257) == 256
uart.flush
raise 'UART wrong RX count' unless uart.bytes_available == 256 && uart.read(256) == 'z' * 256
raise 'UART TX requires flush to complete' unless uart.write('a' * 256) == 256 && uart.bytes_available == 256
raise 'UART overflow fixture could not send' unless uart.write('b') == 1
uart_error(RuntimeError, 'Driver failure') { uart.bytes_available }
raise 'UART overflow corrupted queued bytes' unless uart.read_nonblock(256) == 'a' * 256
uart.close
uart.close
uart_error(RuntimeError, 'Device busy') { uart.read_nonblock(0) }

uart = UART.new(nil, baud: 115200, timeout: 5)
raise 'UART wrong selected speed' unless NativeFixture.uart_baud == 115200
raise 'UART timeout fixture failed to start TX' unless uart.write('p') == 1
uart.flush
raise 'UART read timeout did not return partial bytes' unless uart.read(2) == 'p'
NativeFixture.uart_control(1, 0)
raise 'UART timeout fixture failed to start TX' unless uart.write('q') == 1
uart_error(RuntimeError, 'Device timeout') { uart.flush }
raise 'UART reused a cancelling DMA slot' unless uart.write('r') == 0
NativeFixture.uart_control(0, 0)
raise 'UART cancelled TX leaked into RX' unless uart.bytes_available == 0
uart.close

$uart_worker_ready = true
100.times do
  break if $old_uart
  sleep_ms(1)
end
raise 'UART worker did not acquire UART' unless $old_uart
uart_error(RuntimeError, 'Device busy') { $old_uart.write('s') }
uart_error(RuntimeError, 'Device busy') { $old_uart.close }
worker = Task.get('uart_worker')
NativeFixture.uart_control(1, 1)
worker.terminate
worker.rewind
worker.run
100.times do
  break if $uart_worker_busy
  sleep_ms(1)
end
raise 'UART released early on restart' unless $uart_worker_busy
NativeFixture.uart_control(1, 0)
$uart_worker_retry = true
100.times do
  break if $new_uart
  sleep_ms(1)
end
raise 'UART did not release after stop' unless $new_uart
$old_uart.close
$uart_worker_done = true
100.times do
  break if worker.status == 'DORMANT'
  sleep_ms(1)
end
NativeFixture.uart_control(0, 0)
uart = UART.new(30)
raise 'UART retained stale data across owners' unless uart.bytes_available == 0
uart.close

class UART
  def sleep_ms(ms)
    $uart_sleeps += 1
    raise 'UART kept waiting after the final sample' unless $uart_sleeps == 1
    NativeFixture.uart_clock($uart_arrival)
    NativeFixture.uart_control(0, 0)
    NativeFixture.uart_clock(5) if $uart_arrival < 5
  end
end

[4, 6].each do |arrival|
  uart = UART.new(30, timeout: 5)
  NativeFixture.uart_control(1, 0)
  NativeFixture.uart_clock(0)
  raise 'UART deadline fixture failed to queue data' unless uart.write('bytes!') == 6
  $uart_arrival = arrival
  $uart_sleeps = 0
  raise 'UART read missed bytes buffered at the final sample' unless uart.read(5) == 'bytes'
  raise 'UART read did not wait for the test input' unless $uart_sleeps == 1
  raise 'UART read consumed beyond its requested count' unless uart.read_nonblock(1) == '!'
  NativeFixture.uart_clock(-1)
  uart.close
end

uart = UART.new(30, timeout: 5)
NativeFixture.uart_control(1, 0)
NativeFixture.uart_clock(0)
raise 'UART partial deadline fixture failed to queue data' unless uart.write('ab') == 2
$uart_arrival = 4
$uart_sleeps = 0
raise 'UART did not return partial data at the final sample' unless uart.read(5) == 'ab'
raise 'UART partial read did not end at the deadline' unless $uart_sleeps == 1
NativeFixture.uart_clock(-1)
uart.close
puts 'PASS: UART binary transfers, timeouts and task ownership'
