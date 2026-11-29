unless $old_uart
  sleep_ms(1) until $uart_unblock
  $uart_unblocked = true
  NativeFixture.uart_control(0, 0)
  [4, 6].each do |arrival|
    sleep_ms(1) until $uart_arrival == arrival
    NativeFixture.uart_clock(arrival)
    NativeFixture.uart_control(0, 0)
    NativeFixture.uart_clock(5) if arrival < 5
  end
end
sleep_ms(1) until $uart_worker_ready
Task.get.name = 'uart_worker'
if $old_uart
  begin
    UART.new(30)
    raise 'UART reopened before close acknowledgement'
  rescue RuntimeError => error
    raise unless error.message == 'Device busy'
    $uart_worker_busy = true
  end
  sleep_ms(1) until $uart_worker_retry
  $new_uart = UART.new(30)
  raise 'UART replacement received stale data' unless $new_uart.bytes_available == 0
else
  NativeFixture.uart_control(1, 0)
  $old_uart = UART.new(30)
  raise 'UART worker did not queue data' unless $old_uart.write('old') == 3
end
sleep_ms(1) until $uart_worker_done
