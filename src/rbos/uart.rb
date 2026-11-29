class UART
  def read(count)
    data = read_nonblock(count)
    return data if data.bytesize == count
    limit = __timeout_ms
    started = __clock_ms
    while data.bytesize < count && ((__clock_ms - started) & 0x3fffffff) < limit
      sleep_ms(1)
      break if ((__clock_ms - started) & 0x3fffffff) >= limit
      data << read_nonblock(count - data.bytesize)
    end
    data
  end

  def flush
    limit = __timeout_ms
    started = __clock_ms
    until __tx_status
      __tx_timeout if ((__clock_ms - started) & 0x3fffffff) >= limit
      sleep_ms(1)
    end
    nil
  end
end
