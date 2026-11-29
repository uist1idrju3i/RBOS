class I2C
  def write(address, *outputs)
    __transfer(address, nil, outputs)
  end

  def read(address, count, *outputs)
    raise TypeError, "Expected I2C read length" if count.nil?
    __transfer(address, count, outputs)
  end

  alias write_then_read read

  def __transfer(address, count, outputs)
    __start(address, count, outputs)
    begin
      loop do
        result = __poll
        return result unless result.nil?
        sleep_ms(1)
      end
    ensure
      __cancel
    end
  end
end
