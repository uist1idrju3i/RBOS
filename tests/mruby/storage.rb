def storage_error(message)
  begin
    yield
  rescue RuntimeError => error
    raise message unless error.message == message
    return
  end
  raise message
end

raise 'storage absent key' unless Storage.ready? && Storage[0].nil?
value = "\x00\xffdata"
Storage[0] = value
value << 'changed'
raise 'storage write must be pending' if Storage.ready?
storage_error('Device busy') { Storage[0] }
storage_error('Device busy') { Storage.delete(0) }
storage_error('Device busy') { Storage[1] = 'other' }
NativeFixture.storage_control(0)
raise 'storage binary copy' unless Storage.ready? && Storage[0] == "\x00\xffdata"

Storage[0] = 'interrupted'
NativeFixture.storage_control(1)
raise 'storage old committed value was lost' unless Storage[0] == "\x00\xffdata"

Storage[7] = ''
NativeFixture.storage_control(0)
raise 'storage empty value' unless Storage[7] == ''
Storage.delete(7)
NativeFixture.storage_control(1)
raise 'storage interrupted delete' unless Storage[7] == ''
Storage.delete(7)
NativeFixture.storage_control(0)
raise 'storage delete persisted' unless Storage[7].nil?

Storage[1] = 'x' * 24
NativeFixture.storage_control(0)
raise 'storage max value' unless Storage[1] == 'x' * 24
NativeFixture.storage_control(3)
storage_error('Driver failure') { Storage[1] }
raise 'storage damage spread to another key' unless Storage[0] == "\x00\xffdata"
Storage[1] = 'repair'
NativeFixture.storage_control(0)
raise 'storage repair failed' unless Storage[1] == 'repair'
Storage[1] = 'failed'
NativeFixture.storage_control(2)
storage_error('Driver failure') { Storage.ready? }
NativeFixture.storage_control(1)
raise 'storage failed write replaced value' unless Storage[1] == 'repair'
puts 'PASS: Storage async writes, recovery and binary values'
