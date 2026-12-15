// Script details của node Create Alarm: lưu số đo và nguồn để đối chiếu demo.
// Không đặt đoạn này vào Script Filter: node details cần trả object, không phải boolean.
return {
    temperature: msg.temperature,
    unit: "C",
    sampleSource: msg.sampleSource,
    sampleSeq: msg.sampleSeq
};
