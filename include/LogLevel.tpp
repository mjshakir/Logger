#pragma once
//--------------------------------------------------------------
// Public
//--------------------------------------------------------------
template <typename Base>
template <typename Context>
auto Logger::LogLevelFormat<Base>::format(LogLevel level, Context& context) const {
    //--------------------------
    return Base::format(level_name(level), context);
    //--------------------------
}// end auto Logger::LogLevelFormat<Base>::format(LogLevel level, Context& context) const
//--------------------------------------------------------------
