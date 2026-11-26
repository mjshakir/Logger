#pragma once
//--------------------------------------------------------------
// Public
//--------------------------------------------------------------
template <typename Base>
template <typename Context>
auto Logger::LogRecordFormat<Base>::format(const LogRecord& record, Context& context) const {
    //--------------------------
    return Base::format(record.formatted_message, context);
    //--------------------------
}// end auto Logger::LogRecordFormat<Base>::format(const LogRecord& record, Context& context) const
//--------------------------------------------------------------
