class SPI
  def write(*outputs)
    __transfer(outputs, nil)
  end

  def read(count)
    raise TypeError, "Expected SPI read length" if count.nil?
    __transfer([], count)
  end

  def transfer(output, additional_read_bytes = 0)
    raise TypeError, "Expected SPI read length" if additional_read_bytes.nil?
    __transfer([output], additional_read_bytes)
  end

  def __transfer(outputs, additional_read_bytes)
    __start(outputs, additional_read_bytes)
    begin
      loop do
        result = __poll
        return additional_read_bytes.nil? ? nil : result unless result.nil?
        sleep_ms(1)
      end
    ensure
      __cancel
    end
  end
end
