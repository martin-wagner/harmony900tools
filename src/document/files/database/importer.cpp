// SPDX-License-Identifier: LGPL-2.1-or-later

#include <boost/algorithm/string.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "lib/qtHelpers.h"
#include "lib/uid.h"
#include "importer.h"
#include "bin/codec/decode.h"
#include "bin/codec/encode.h"
#include "document/data/items/device.h"
#include "document/data/items/jsonSerialise.h"
#include "document/config.h"

using namespace nlohmann;
using namespace std;

namespace document
{
namespace files
{

Database::Database(QObject *parent) :
    QObject(parent)
{
  clear();
}

bool Database::setDatabase(const DatabasePaths &paths)
{
  json j;

  auto keyMnf = strq(keyCatalogueMnf);
  auto keyMnfName = strq(keyCatalogueMnfName);
  auto keyDev = strq(keyCatalogueDev);
  auto keyDevName = strq(keyCatalogueDevName);
  auto keyDevType = strq(keyCatalogueDevType);
  auto keyDevId = strq(keyCatalogueDevId);
  auto keyDevLine = strq(keyCatalogueDevLine);

  if (!paths.valid()) {
    clear();
    return false;
  }
  if (paths == d) {
    //no change, keep current data
    return true;
  }
  clear();
  d = paths;

  auto size = QFile(d.catalogue).size();
  if (size == 0) {
    emit writeLog(LogLevel::Error, tr("load: %1 is empty").arg(d.catalogue),
        ContentType::PlainText);
    clear();
    return false;
  }

#ifdef _WIN32
  ifstream f(d.catalogue.toStdWString().c_str(), ios::binary);
#else
  ifstream f(d.catalogue.toUtf8(), ios::binary);
#endif
  if (!f.is_open()) {
    emit writeLog(LogLevel::Error,
        tr("load: failed to open %1").arg(d.catalogue), ContentType::PlainText);
    clear();
    return false;
  }
  try {
    j = json::parse(f);
  } catch (const json::parse_error &e) {
    emit writeLog(LogLevel::Error,
        tr("load: Json parse error at byte %1: %2").arg(e.byte).arg(
            QString(e.what())), ContentType::PlainText);
    clear();
    return false;
  } catch (const json::exception &e) {
    emit writeLog(LogLevel::Error,
        tr("load: Json error [%1]: %2").arg(e.id).arg(QString(e.what())),
        ContentType::PlainText);
    clear();
    return false;
  }

  if (!j.contains(strq(keyCatalogueVersion))
      || !j.at(strq(keyCatalogueVersion)).is_number_unsigned()) {
    emit writeLog(LogLevel::Error,
        tr("load %1: missing or invalid version entry").arg(d.catalogue),
        ContentType::PlainText);
    clear();
    return false;
  }
  auto version = j.at(strq(keyCatalogueVersion)).get<uint32_t>();
  if (version != catalogueVersion) {
    emit writeLog(LogLevel::Error,
        tr("load %1: unsupported version %2").arg(d.catalogue).arg(version),
        ContentType::PlainText);
    clear();
    return false;
  }

  if (!j.contains(keyMnf)) {
    emit writeLog(LogLevel::Error,
        tr("load %1: no Manufacturer entries").arg(d.catalogue),
        ContentType::PlainText);
    clear();
    return false;
  }

  if (!j.at(keyMnf).is_array()) {
    emit writeLog(LogLevel::Error,
        tr("load %1: Manufacturers is not an array").arg(d.catalogue),
        ContentType::PlainText);
    clear();
    return false;
  }
  for (const auto &mnfEntry : j.at(keyMnf)) {
    Manufacturer manufacturer;

    if (!mnfEntry.contains(keyMnfName)
        || !mnfEntry.at(keyMnfName).is_string()) {
      emit writeLog(LogLevel::Notice,
          tr("load %1: Manufacturer entry missing Name").arg(d.catalogue),
          ContentType::PlainText);
      continue;
    }
    manufacturer.name = QString::fromStdString(
        mnfEntry.at(keyMnfName).get<string>());
    QString mnfKey = normaliseKey(manufacturer.name);

    if (!mnfEntry.contains(keyDev) || !mnfEntry.at(keyDev).is_array()) {
      emit writeLog(LogLevel::Notice,
          tr("load %1: Manufacturer %2 missing Devices").arg(d.catalogue).arg(
              manufacturer.name), ContentType::PlainText);
      continue;
    }

    for (const auto &devEntry : mnfEntry.at(keyDev)) {
      Device device;

      if (!devEntry.contains(keyDevName)
          || !devEntry.at(keyDevName).is_string()) {
        emit writeLog(LogLevel::Notice,
            tr("load %1: Device entry missing Name (%2)").arg(d.catalogue).arg(
                manufacturer.name), ContentType::PlainText);
        continue;
      }
      if (!devEntry.contains(keyDevType)
          || !devEntry.at(keyDevType).is_number_unsigned()) {
        emit writeLog(LogLevel::Notice,
            tr("load %1: Device entry missing Type (%2)").arg(d.catalogue).arg(
                manufacturer.name), ContentType::PlainText);
        continue;
      }
      if (!devEntry.contains(keyDevId)
          || !devEntry.at(keyDevId).is_number_unsigned()) {
        emit writeLog(LogLevel::Notice,
            tr("load %1: Device entry missing Id (%2)").arg(d.catalogue).arg(
                manufacturer.name), ContentType::PlainText);
        continue;
      }
      if (!devEntry.contains(keyDevLine)
          || !devEntry.at(keyDevLine).is_number_unsigned()) {
        emit writeLog(LogLevel::Notice,
            tr("load %1: Device entry missing Line (%2)").arg(d.catalogue).arg(
                manufacturer.name), ContentType::PlainText);
        continue;
      }

      device.name = QString::fromStdString(
          devEntry.at(keyDevName).get<string>());
      auto typeValue = devEntry.at(keyDevType).get<uint32_t>();

      device.type = data::Enum<data::DatabaseDeviceType>(
          static_cast<data::DatabaseDeviceType>(typeValue));
      device.id = devEntry.at(keyDevId).get<uint64_t>();
      device.line = devEntry.at(keyDevLine).get<uint64_t>();

      auto devKey = normaliseKey(device.name);
      manufacturer.devices.emplace(devKey, device);
    }

    db.emplace(mnfKey, move(manufacturer));
  }

  for (const auto &entry : db) {
    deviceCount += entry.second.devices.size();
  }

  return protocolDatabase.setDatabase(paths);
}

QStringList Database::findManufacturers(const QString &substr) const
{
  QStringList result;
  QString key = normaliseKey(substr);

  for (const auto &entry : db) {
    if (entry.first.contains(key)) {
      result.append(entry.second.name);
    }
  }

  return result;
}

QStringList Database::findDevices(const QString &substr,
    QString *manufacturerName) const
{
  QStringList result;
  QString key = normaliseKey(substr);

  for (const auto &mnfEntry : db) {
    for (const auto &devEntry : mnfEntry.second.devices) {
      if (devEntry.first.contains(key)) {
        result.append(devEntry.second.name);
        if (manufacturerName != nullptr) {
          *manufacturerName = mnfEntry.second.name;
        }
      }
    }
  }

  return result;
}

QStringList Database::findDevices(const QString &manufacturerName,
    const QString &substr) const
{
  QStringList result;

  auto mnfIt = db.find(normaliseKey(manufacturerName));
  if (mnfIt == db.end()) {
    return result;
  }

  QString key = normaliseKey(substr);

  for (const auto &entry : mnfIt->second.devices) {
    if (entry.first.contains(key)) {
      result.append(entry.second.name);
    }
  }

  return result;
}

Database::Device Database::getDeviceInfo(const QString &manufacturerName,
    const QString &deviceName) const
{
  auto mnf = normaliseKey(manufacturerName);
  auto dev = normaliseKey(deviceName);

  try {
    auto &data = db.at(mnf).devices.at(dev);
    return data;
  } catch (out_of_range&) {
    return Device();
  }
}

bool files::Database::importDevice(const QString &manufacturerName,
    const QString &deviceName, Config &config, bool tryConvertProtocol) const
{
  auto source = getDeviceInfo(manufacturerName, deviceName);
  if (source.name.isEmpty()) {
    return false;
  }
  return importDevice(source, config, tryConvertProtocol);
}

bool files::Database::importDevice(const Device &source, Config &config,
    bool tryConvertProtocol) const
{
  json j;
  string line;

  if (d.devices.isEmpty()) {
    return false;
  }

  auto size = QFile(d.devices).size();
  if (size == 0) {
    emit writeLog(LogLevel::Error, tr("load: %1 is empty").arg(d.devices),
        ContentType::PlainText);
    return false;
  }

#ifdef _WIN32
  ifstream f(d.devices.toStdWString().c_str(), ios::binary);
#else
  ifstream f(d.devices.toUtf8(), ios::binary);
#endif
  if (!f.is_open()) {
    emit writeLog(LogLevel::Error, tr("load: failed to open %1").arg(d.devices),
        ContentType::PlainText);
    return false;
  }

  for (uint64_t i = 0; i <= source.line; i++) {
    if (!getline(f, line)) {
      emit writeLog(LogLevel::Error,
          tr("load %1: line %2 not found").arg(d.devices).arg(source.line),
          ContentType::PlainText);
      return false;
    }
  }

  try {
    j = json::parse(line);
  } catch (const json::parse_error &e) {
    emit writeLog(LogLevel::Error,
        tr("load %1: Json parse error at line %2, byte %3: %4").arg(d.devices).arg(
            source.line).arg(e.byte).arg(QString(e.what())),
        ContentType::PlainText);
    return false;
  } catch (const json::exception &e) {
    emit writeLog(LogLevel::Error,
        tr("load %1: Json error at line %2 [%3]: %4").arg(d.devices).arg(
            source.line).arg(e.id).arg(QString(e.what())),
        ContentType::PlainText);
    return false;
  }

  if ((!j.contains("id")) || !j.at("id").is_number_unsigned()) {
    emit writeLog(LogLevel::Error,
        tr("load %1: line %2 has no id").arg(d.devices).arg(source.line),
        ContentType::PlainText);
    return false;
  }

  auto id = j.at("id").get<uint64_t>();
  if (id != source.id) {
    emit writeLog(LogLevel::Error,
        tr("load %1: line %2 id mismatch (expected %3, got %4)").arg(d.devices).arg(
            source.line).arg(source.id).arg(id), ContentType::PlainText);
    return false;
  }

  config.beginMacro(tr("Import Device %1").arg(source.name));
  try {
    auto ret = importDevice(j, config, tryConvertProtocol);
    config.endMacro();
    return ret;
  } catch (const json::exception &e) {
    emit writeLog(LogLevel::Error,
        tr("load %1: Json error at line %2 [%3]: %4").arg(d.devices).arg(
            source.line).arg(e.id).arg(QString(e.what())),
        ContentType::PlainText);
  }
  config.endMacro();
  return false;
}

QList<Database::DeviceKey> Database::pickaxe(
    const QMap<QString, QStringList> &mountain,
    const map<string, LearnedCommand> &picks,
    const document::Config &config) const
{
  int peak;
  int level;
  uint64_t lineNo;
  size_t next;
  QList<Database::DeviceKey> ret;
  PickAxes pickaxes;
  string line;
  std::vector<std::pair<QString, Device>> rocks;

  pickaxeAbort = false;

  if (d.devices.isEmpty()) {
    return ret;
  }
  auto size = QFile(d.devices).size();
  if (size == 0) {
    emit writeLog(LogLevel::Error, tr("pick: %1 is empty").arg(d.devices),
        ContentType::PlainText);
    return ret;
  }

#ifdef _WIN32
  ifstream f(d.devices.toStdWString().c_str(), ios::binary);
#else
  ifstream f(d.devices.toUtf8(), ios::binary);
#endif
  if (!f.is_open()) {
    emit writeLog(LogLevel::Error, tr("pick: failed to open %1").arg(d.devices),
        ContentType::PlainText);
    return ret;
  }

  auto res = makePickAxes(picks, pickaxes, config);
  if (res != true) {
    emit writeMsg(tr("pickaxe creation failed. Re-learn and try again!"));
    return ret;
  }

  //collect the devices from the caller once, then sort them by line so the
  //database file is read in a single forward pass
  for (auto it = mountain.cbegin(); it != mountain.cend(); it++) {
    const auto &mnf = it.key();
    for (const auto &boulder : it.value()) {
      auto rock = getDeviceInfo(mnf, boulder);
      if (rock.name.isEmpty()) {
        //should not happen
        continue;
      }
      rocks.emplace_back(mnf, rock);
    }
  }
  std::sort(rocks.begin(), rocks.end(), [](const auto &a, const auto &b) {
    return a.second.line < b.second.line;
  });

  if (pickaxeAbort) {
    return ret;
  }

  peak = static_cast<int>(rocks.size());
  level = 0;
  emit pickaxeProgress(level, peak);

  lineNo = 0;
  next = 0;
  while ((next < rocks.size()) && getline(f, line)) {
    while ((next < rocks.size()) && (rocks[next].second.line == lineNo)) {
      if (pickaxeAbort) {
        //present what we already have
        return ret;
      }
      pickRock(rocks[next].first, rocks[next].second, pickaxes, line, ret);
      level++;
      emit pickaxeProgress(level, peak);
      next++;
    }
    lineNo++;
  }
  for (; next < rocks.size(); next++) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: line %2 not found").arg(d.devices).arg(
            rocks[next].second.line), ContentType::PlainText);
  }
  return ret;
}

void Database::clear()
{
  db.clear();
  deviceCount = 0;
  pickaxeAbort = false;
  d = DatabasePaths();
}

QString Database::normaliseKey(const QString &s)
{
  QString result;
  result.reserve(s.size());

  for (const QChar &c : s) {
    if (c.isLetterOrNumber() && (c.unicode() < 128)) {
      result.append(c.toLower());
    }
  }

  return result;
}

bool Database::importDevice(const json &j, Config &config,
    bool tryConvertProtocol) const
{
  bool ret = true;

  bool hasChannelTuningFeature = false;
  bool hasInputFeature = false;
  bool hasPowerFeature = false;
  bool hasInternalStateFeature = false;
  bool hasOutputFeature = false;
  detectDeviceFeatures(j, hasChannelTuningFeature, hasInputFeature,
      hasPowerFeature, hasInternalStateFeature, hasOutputFeature);

  //don't use devices id from database, create instance id when adding to project
  data::item::Device device(0);
  auto &jd = j.at("device");

  //description
  auto deviceType =
      static_cast<data::DatabaseDeviceType>(jd.at("DeviceType").get<int>());
  device.type.set(mapDatabaseDeviceType(deviceType));
  data::serialiser::fromJson(jd, "Manufacturer", device.mnf);
  data::serialiser::fromJson(jd, "Model", device.model);
  data::serialiser::fromJson(jd, "Name", device.label);

  //properties
  if (hasPowerFeature) {
    auto jp = getFeature(j, "PowerFeature");
    data::serialiser::fromJson(jp, "IsPowerAlwaysOn", device.manualPower);
    data::serialiser::fromJson(jp, "IsPoweredOnBetweenActivities",
        device.alwaysOn);
  }
  auto display = hasCapability(jd, Capabilities::IS_DISPLAY);
  if (display) {
    device.isDisplayDevice.set(true).setIncluded(data::Used::YES);
  }
//  auto tuner = hasCapability(jd, Capabilities::HAS_TUNER_INPUT);
//  if (tuner) {
//    d.tunerInput.set(data::TunerInput::Tuner).setIncluded(data::Used::YES);
//  } todo do we need to check this?
  if (hasChannelTuningFeature) {
    device.tunerInput.set(data::TunerInput::Tuner).setIncluded(data::Used::YES);
  }
  data::serialiser::fromJson(jd, "IsScartCableSupported", device.scart);
  //fixme more?

  //delays
  data::serialiser::fromJson(jd, "InterDeviceDelay",
      device.getIrCommands().pressPreSilenceMs);
  data::serialiser::fromJson(jd, "InterKeyDelay",
      device.getIrCommands().pressInterKeyMs);
  data::serialiser::fromJson(jd, "HoldInterDeviceDelay",
      device.getIrCommands().holdPreSilenceMs);
  data::serialiser::fromJson(jd, "HoldInterKeyDelay",
      device.getIrCommands().holdInterKeyMs);

  //data
  if (j.contains("commands") && j.at("commands").is_array()) {
    ret &= commands(j, device, config, tryConvertProtocol);
  }
  ret &= readChannelTuningFeature(j, device, config, hasChannelTuningFeature);
  ret &= readPowerFeature(j, device, config, hasPowerFeature);
  ret &= readInputFeature(j, device, config, hasInputFeature);
  ret &= readInternalStateFeatures(j, device, config, hasInternalStateFeature);
  ret &= readOutputFeature(j, device, config, hasOutputFeature);

  ret &= config.modify().addDeviceCommand(device, -1);
  return ret;
}

bool files::Database::commands(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool tryConvertProtocol) const
{
  bool ret = true;

  for (const auto &cmd : j.at("commands")) {
    //CommandTypeId value maps mostly to >>hard button<< enum, but can also contain
    //buttons we don't have. In this case, a soft button is created instead. Without
    //it no button can be created.
    if (!cmd.contains("CommandTypeId")) {
      continue;
    }
    auto res = command(cmd, device, config, tryConvertProtocol);
    if (!res) {
      ret = false;
      continue;
    }
    //add button only if parsing / creating command was successful
    auto cmdTypeStr = cmd.at("CommandTypeId").get<string>();
    auto cmdTypeEnum = data::Enum<data::HardButtons>(cmdTypeStr);
    if (cmdTypeEnum.getValue() == data::HardButtons::Unknown) {
      ret &= softButton(cmd, cmdTypeStr, device);
    } else {
      ret &= hardButton(cmd, cmdTypeStr, device);
    }
  }
  return ret;
}

bool files::Database::command(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool tryConvertProtocol) const
{
  string protocolName;
  int protocolIndex = -1;
  bool success;
  data::item::ProtoCommand cmd;

  if (j.contains("Raw") && !j.at("Raw").is_null()) {
    //fixme used by 19 of approx. 270000 devices. not worth the effort.
    emit writeLog(LogLevel::Warning,
        tr("import %1: RAW commands not supported").arg(
            qstr(device.label.get())), ContentType::PlainText);
    return false;
  }

  data::serialiser::fromJson(j, "Name", cmd.name);
  if (cmd.name.get().empty()) {
    return false;
  }
  if (boost::iequals(cmd.name.get(), "Unknown")) {
    return false;
  }
  if (device.getIrCommands().nameExists(cmd.name.get())) {
    emit writeLog(LogLevel::Warning,
        tr("import %1: COMMAND already exists (%2)").arg(
            qstr(device.label.get())).arg(qstr(cmd.name.get())),
        ContentType::PlainText);
  }
  if (!j.contains("ProtocolId") || !j.at("ProtocolId").is_number_unsigned()
      || !j.contains("KeyCode") || !j.at("KeyCode").is_string()) {
    emit writeLog(LogLevel::Warning,
        tr("import %1: PROTO data missing/invalid").arg(
            qstr(device.label.get())), ContentType::PlainText);
    return false;
  }
  auto protocolId = j.at("ProtocolId").get<uint32_t>();
  auto protocol = protocolDatabase.getProtocol(protocolId, &protocolName);
  if (protocol.isEmpty()) {
    //protocol name only valid when parsing succeeds
    emit writeLog(LogLevel::Warning,
        tr("import: PROTO import failed (ID %1: %2)").arg(protocolId).arg(
            protocolDatabase.getErrStr()), ContentType::PlainText);
    return false;
  }

  auto keyCodeStr = j.at("KeyCode").get<string>();
  auto code = protocolDatabase.getCode(qstr(keyCodeStr));
  if (!code.isValid(true)) {
    emit writeLog(LogLevel::Warning,
        tr("import: PROTO code import failed (%1: %2)").arg(qstr(protocolName)).arg(
            protocolDatabase.getErrStr()), ContentType::PlainText);
    return false;
  }
  success = false;
  if (tryConvertProtocol) {
    binary::TimingStream timingData;
    // we "learn" the command: serialise and throw the timings at the IR recognition code
    // then create new code / index from that.
    auto binaryData = code.getData(true);
    auto res = protocol.serialiseIrStream(timingData, binaryData);
    if (res == binary::irProto::Status::OK) {
      auto decoder = binary::codec::Decode(timingData,
          static_cast<int>(protocol.getClock()));
      auto &data = decoder.getData();
      if (data.decoded == binary::codec::Status::OK) {
        //the following:
        // - places the protocol in the project
        // - replaces the protocol variable with the detected one
        // - replaces the code variable with the converted code
        protocolIndex = config.modify().appendLocalIrProtoLibItem(
            data.codeType);
        if (protocolIndex >= 0) {
          //from here we are doomed to succeed
          cmd.codeType.set(data.codeType);
          cmd.libName.set(data.codeString);
          cmd.irAddress.set(data.address);
          cmd.irCommand.set(data.command);
          cmd.irBitCount.set(data.data.size());
          cmd.irBitData.set(binary::irProto::Code::listToU64bits(data.data));
          protocol = config.data().getProtocolLib().accessProtocol(
              protocolIndex);
          code = binary::codec::encode(protocolIndex, protocol, data.codeType,
              data.codeString, data.address, data.command, data.data);
          if (!code.isValid()) {
            emit writeLog(LogLevel::Warning,
                tr("import: PROTO code converting failed"),
                ContentType::PlainText);
            return false;
          }
        }
        success = true;
      } else {
        emit writeLog(LogLevel::Debug,
            tr("import: PROTO code %1 not supported (%2), using proprietary").arg(
                qstr(protocolName)).arg((int) data.decoded),
            ContentType::PlainText);
      }
    }
  }
  if (!tryConvertProtocol || !success) {
    //use as-is
    protocolIndex = config.modify().appendDatabaseIrProtoLibItem(protocolName,
        protocol);
    code.changeIndex(protocolIndex);
    cmd.codeType.set(data::CodeType::Proprietary);
  }
  if (protocolIndex < 0) {
    emit writeLog(LogLevel::Warning,
        tr("import: PROTO code adding failed (%1)").arg(qstr(protocolName)),
        ContentType::PlainText);
    return false;
  }
  cmd.protocolIndex.set(protocolIndex);
  cmd.command = code;
  device.getIrCommands().getProtoCommands().push_back(cmd);
  return true;
}

bool files::Database::softButton(const nlohmann::json &j, const string &type,
    data::item::Device &device) const
{
  data::item::Button button;

  data::serialiser::fromJson(j, "Name", button.action);
  //validity check in "command()"
  button.name = button.action.get(); //both the same
  button.name.setIncluded(data::Used::YES);
  button.position.set(device.getSoftButtons().size()).setIncluded(
      data::Used::YES);
  device.getSoftButtons().push_back(button);
  return true;
}

bool files::Database::hardButton(const nlohmann::json &j, const string &type,
    data::item::Device &device) const
{
  data::item::Button button;

  data::serialiser::fromJson(j, "Name", button.action);
  if (button.action.get().empty()) {
    button.action.set(type);
  }
  button.name.set(type).setIncluded(data::Used::YES);
  device.getHardButtons().push_back(button);
  return true;
}

void Database::detectDeviceFeatures(const json &j,
    bool &hasChannelTuningFeature, bool &hasInputFeature, bool &hasPowerFeature,
    bool &hasInternalStateFeature, bool &hasOutputFeature) const
{
  hasChannelTuningFeature = false;
  hasInputFeature = false;
  hasPowerFeature = false;
  hasInternalStateFeature = false;
  hasOutputFeature = false;

  if (!j.contains("features") || !j.at("features").is_array()) {
    return;
  }

  for (const auto &feature : j.at("features")) {
    if (!feature.contains("__type")) {
      continue;
    }

    const string type = feature.at("__type").get<string>();

    if (type == "ChannelTuningFeature") {
      hasChannelTuningFeature = true;
    } else if (type == "InputFeature") {
      hasInputFeature = true;
    } else if (type == "PowerFeature") {
      hasPowerFeature = true;
    } else if (type == "InternalStateFeature") {
      hasInternalStateFeature = true;
    } else if (type == "OutputFeature") {
      hasOutputFeature = true;
    }
  }
}

const json& Database::Database::getFeature(const json &j, const string &type,
    int index) const
{
  int count;

  if (!j.contains("features") || !j.at("features").is_array()) {
    throw runtime_error("features array missing");
  }

  count = 0;
  for (const auto &feature : j.at("features")) {
    if (feature.contains("__type")
        && feature.at("__type").get<string>() == type) {
      if (count == index) {
        return feature;
      }
      count++;
    }
  }

  throw runtime_error(
      "feature not found: " + type + " at index " + to_string(index));
}

bool Database::readChannelTuningFeature(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool hasFeature) const
{
  data::item::Numpad num;
  data::item::Digits digits;
  data::item::DeviceAction a;

  //this only verifies that the entry in the json exists.
  if (!hasFeature) {
    return true;
  }
  auto jctf = getFeature(j, "ChannelTuningFeature");

  //this verifies that we actually support it.
  auto haveChannels = jctf.at("State").get<int>();
  if (haveChannels != 1) {
    return true;
  }
  //this verifies that we have the commands 0 ... 9. this also builds the digits
  //actions, those use the same data for all entries.
  for (int i = 0; i < digits.size(); i++) {
    auto cmd = device.getIrCommands().getProtoCommand(to_string(i));
    if (cmd == nullptr) {
      //at least one command is missing. assume invalid data.
      return false;
    }
    //the action is always sequence size 1 with the number button press
    //beging the item.
    data::item::SequenceItem item;
    item.opcode.set(data::Operation::SendCommand);
    item.cmd.set(to_string(i)).setIncluded(data::Used::YES);
    item.mod.set(data::Modifier::Press).setIncluded(data::Used::YES);
    digits[i].sequence.push_back(item);
  }
  if (jctf.at("FixedDigits").is_null()) {
    num.fixedDigits.set(0).setIncluded(data::Used::YES);
    num.first = digits;
  } else {
    data::serialiser::fromJson(jctf, "FixedDigits", num.fixedDigits);
    num.first = digits;
    num.middle = digits;
    num.last = digits;
  }

  auto res = checkReadActionSequences("StartActions", jctf, a);
  if (res == true) {
    num.start = a;
  }
  res = checkReadActionSequences("GreaterTenActions", jctf, a);
  if (res == true) {
    num.greaterTen = a;
  }
  res = checkReadActionSequences("GreaterHundredActions", jctf, a);
  if (res == true) {
    num.greaterHundred = a;
  }
  res = checkReadActionSequences("FinishActions", jctf, a);
  if (res == true) {
    num.finish = a;
  }
  device.getNumpad() = num;
  return true;
}

bool Database::readInputFeature(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool hasFeature) const
{
  data::item::StateMachine sm;
  bool res;

  if (!hasFeature) {
    return true;
  }
  auto jif = getFeature(j, "InputFeature");

  if (!jif.contains("Inputs") || !jif.at("Inputs").is_array()
      || jif.at("Inputs").empty()) {
    //no inputs available
    return true;
  }
  //pull base data
  sm.smType.set(data::StateMachineDeviceType::Input);
  if (!jif.contains("InputDelay")
      || !jif.at("InputDelay").is_number_integer()) {
    return true;
  }
  auto inputDelay = jif.at("InputDelay").get<int>();
  if (inputDelay < MIN_INPUT_DELAY_MS) {
    inputDelay = MIN_INPUT_DELAY_MS;
  }
  sm.delayMs.set(inputDelay).setIncluded(data::Used::YES);

  //pull the states / actions
  res = readStateMachine("Inputs", "InputName", jif, sm,
      data::ActionType::SetAction);
  if (res == true) {
    device.getStateMachines().push_back(sm);
  } else {
    emit writeLog(LogLevel::Debug,
        tr("import: Input %1 empty or invalid").arg(
            sm.smType.get().getQString()), ContentType::PlainText);
  }
  return true;
}

bool Database::readPowerFeature(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool hasFeature) const
{
  data::item::StateMachine sm;
  data::item::DeviceAction a;
  bool res;

  if (!hasFeature) {
    return true;
  }
  auto jpf = getFeature(j, "PowerFeature");

  //pull base data
  sm.smType.set(data::StateMachineDeviceType::Power);
  if (!jpf.contains("PowerOnDelay")
      || !jpf.at("PowerOnDelay").is_number_integer()) {
    return true;
  }
  auto powerOnDelay = jpf.at("PowerOnDelay").get<int>();
  if (powerOnDelay < MIN_POWER_DELAY_MS) {
    powerOnDelay = MIN_POWER_DELAY_MS;
  }
  sm.delayMs.set(powerOnDelay).setIncluded(data::Used::YES);

  //pull power info
  auto powerType = jpf.at("PowerTypeId").get<int>();
  switch (powerType) {
    case 1: { //discrete on/off
      res = checkReadActionSequences("PowerOffActions", jpf, a);
      if (res != true) {
        return false;
      }
      a.actionType.set(data::ActionType::SetAction).setIncluded(
          data::Used::YES);
      sm.discrete.states.push_back("Off");
      sm.discrete.enterStateAction.push_back(a);

      res = checkReadActionSequences("PowerOnActions", jpf, a);
      if (res != true) {
        return false;
      }
      a.actionType.set(data::ActionType::ChangeAction).setIncluded(
          data::Used::YES);
      sm.discrete.states.push_back("On");
      sm.discrete.enterStateAction.push_back(a);
      break;
    }
    case 2: { //relative toggle
      sm.relative.states.push_back("Off");
      sm.relative.states.push_back("On");
      res = checkReadActionSequences("PowerToggleActions", jpf, a);
      if (res != true) {
        return false;
      }
      a.actionType.set(data::ActionType::NextAction).setIncluded(
          data::Used::YES);
      sm.relative.nextStateAction = a;
      res = checkReadActionSequences("PowerOnResetActions", jpf, a);
      if (res == true) {
        a.actionType.set(data::ActionType::ResetAction).setIncluded(
            data::Used::YES);
        sm.relative.resetAction = a;
      }
      break;
    }
    default:
      //no power
      return true;
  }
  device.getStateMachines().push_back(sm);
  return true;
}

bool Database::readInternalStateFeatures(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool hasFeature) const
{
  bool ret = true;

  if (!hasFeature) {
    return true;
  }

  for (int i = 0; i < 100; i++) {
    json jisf;
    try {
      jisf = getFeature(j, "InternalStateFeature", i);
    } catch (const runtime_error&) {
      //done
      break;
    }
    ret &= readInternalStateFeature(jisf, device, config); //outside try/catch!
  }

  return ret;
}

bool Database::readInternalStateFeature(const nlohmann::json &j,
    data::item::Device &device, Config &config) const
{
  data::item::StateMachine sm;
  int valueDelay = 0;
  bool res;

  auto name = j.at("StateName").get<string>();
  if (name.empty()) {
    emit writeLog(LogLevel::Debug, tr("import: InternalStateFeature "
        "without name"), ContentType::PlainText);
    return false;
  }

  //pull base data
  sm.smType = data::Enum<data::StateMachineDeviceType>(name); //might not be one of the named types -- Enum<x> uses string if unknown.
  if (j.contains("ValueDelay") && j.at("ValueDelay").is_number_integer()) {
    valueDelay = j.at("ValueDelay").get<int>();
  }
  if (valueDelay < MIN_INTERNAL_DELAY_MS) {
    valueDelay = MIN_INTERNAL_DELAY_MS;
  }
  sm.delayMs.set(valueDelay).setIncluded(data::Used::YES);

  //pull the states / actions
  res = readStateMachine("StateValues", "StateValueName", j, sm,
      data::ActionType::ChangeAction);
  if (res == true) {
    device.getStateMachines().push_back(sm);
  } else {
    emit writeLog(LogLevel::Debug,
        tr("import: State %1 empty or invalid").arg(
            sm.smType.get().getQString()), ContentType::PlainText);
  }
  return true;
}

bool Database::readOutputFeature(const nlohmann::json &j,
    data::item::Device &device, Config &config, bool hasFeature) const
{
  //no idea what this is used for.
  return true;
}

bool Database::readStateMachine(const string &keyArray, const string &keyName,
    const nlohmann::json &j, data::item::StateMachine &sm,
    data::ActionType discreteActionType) const
{
  bool res;
  data::item::DeviceAction a;

  //pull the states
  for (const auto &js : j.at(keyArray)) {
    //fixme _inputs_ contain "InputOrder", _internals_ not. We currently rely on the order in the json.
    auto name = js.at(keyName).get<string>();
    if (name.empty()) {
      continue;
    }
    res = checkReadActionSequences("Actions", js, a);
    if (res == true) {
      //discrete action (has action assigned to input)
      sm.discrete.states.push_back(name);
      a.actionType.set(discreteActionType).setIncluded(data::Used::YES);
      sm.discrete.enterStateAction.push_back(a);
    } else {
      //relative action (uses general actions)
      a.actionType.set(data::ActionType::NextAction).setIncluded(
          data::Used::YES);
      sm.relative.states.push_back(name);
    }
  }
  //de-duplicate, prefer discrete
  for (int i = 0; i < sm.relative.states.size();) {
    if (find(sm.discrete.states.begin(), sm.discrete.states.end(),
        sm.relative.states[i]) != sm.discrete.states.end()) {
      sm.relative.states.erase(sm.relative.states.begin() + i);
    } else {
      i++;
    }
  }

  if (sm.discrete.states.empty() && sm.relative.states.empty()) {
    //inputs contain no usable data
    emit writeLog(LogLevel::Debug, tr("import: INPUTS data missing"),
        ContentType::PlainText);
    return false;
  }

  //pull non-input related actions
  res = checkReadActionSequences("StartActions", j, a);
  if (res == true) {
    a.actionType.set(data::ActionType::StartAction).setIncluded(
        data::Used::YES);
    sm.startAction = a;
  }
  res = checkReadActionSequences("FinishActions", j, a);
  if (res == true) {
    a.actionType.set(data::ActionType::FinishAction).setIncluded(
        data::Used::YES);
    sm.finishAction = a;
  }
  res = checkReadActionSequences("ResetActions", j, a);
  if (res == true) {
    a.actionType.set(data::ActionType::ResetAction).setIncluded(
        data::Used::YES);
    sm.relative.resetAction = a;
  }
  res = checkReadActionSequences("NextActions", j, a);
  if (res == true) {
    a.actionType.set(data::ActionType::NextAction).setIncluded(data::Used::YES);
    sm.relative.nextStateAction = a;
  }
  res = checkReadActionSequences("PreviousActions", j, a);
  if (res == true) {
    a.actionType.set(data::ActionType::PrevAction).setIncluded(data::Used::YES);
    sm.relative.prevStateAction = a;
  }
  if (!sm.startAction.has_value() && !sm.finishAction.has_value()
      && !sm.relative.resetAction.has_value()
      && !sm.relative.nextStateAction.has_value()
      && !sm.relative.prevStateAction.has_value()
      && sm.discrete.enterStateAction.empty()) {
    //no actions available. this is still a valid state machine, as other states
    //might reference it. doing nothing is OK.
    emit writeLog(LogLevel::Debug,
        tr("import: State machine %1 has no actions").arg(
            sm.smType.get().getQString()), ContentType::PlainText);
  }
  return true;
}

bool files::Database::checkReadActionSequences(const string &key,
    const nlohmann::json &j, data::item::DeviceAction &out) const
{
  data::item::DeviceAction a;
  bool ret = false;

  if (j.contains(key) && j.at(key).is_array() && !j.at(key).empty()) {
    ret = readActionSequences(j.at(key), a);
  }
  out = a;
  return ret;
}

bool Database::readActionSequences(const nlohmann::json &j,
    data::item::DeviceAction &out) const
{
  if (!j.is_array()) {
    return false;
  }

  for (const auto &action : j) {
    data::item::SequenceItem item;
    if (!readActionSequence(action, item)) {
      return false;
    }
    out.sequence.push_back(std::move(item));
  }
  return true;
}

bool Database::readActionSequence(const nlohmann::json &j,
    data::item::SequenceItem &out) const
{
  int devActionType = -1; //transition discriminator, only meaningful for IRDevAction
  data::PropertyEnum<data::DatabaseOperation> dbOperation(
      data::DatabaseOperation::Unknown);

  if (!j.is_object() || !j.contains("__type") || !j["__type"].is_string()) {
    emit writeLog(LogLevel::Warning,
        tr("import: ACTION import failed (__type missing)"),
        ContentType::PlainText);
    return false;
  }
  data::serialiser::fromJson(j, "__type", dbOperation);
  if (dbOperation.get().getValue() == data::DatabaseOperation::Unknown) {
    emit writeLog(LogLevel::Warning,
        tr("import: ACTION import failed (__type %1 unknown)").arg(
            dbOperation.get().getQString()), ContentType::PlainText);
  }
  switch (dbOperation.get().getValue()) {
    case data::DatabaseOperation::IRPressAction:
      out.opcode.set(data::Operation::SendCommand);
      out.mod.set(data::Modifier::Press).setIncluded(data::Used::YES);
      //fixme ignore "Duration" -- nowhere to place...
      break;
    case data::DatabaseOperation::IRDelayAction:
      out.opcode.set(data::Operation::SendDelay);
      break;
    case data::DatabaseOperation::IRHoldAction:
      out.opcode.set(data::Operation::SendCommand);
      out.mod.set(data::Modifier::Hold).setIncluded(data::Used::YES);
      break;
    case data::DatabaseOperation::IRDevAction:
      //DevActionType discriminates the transition kind in the database
      //  1 = force the state value without triggering actions (power-on resets).
      //  2 = set the state value and trigger its matching discrete actions
      //      (input chains like Input -> Screen -> IR command),
      if (j.contains("DevActionType")
          && j.at("DevActionType").is_number_integer()) {
        devActionType = j.at("DevActionType").get<int>();
      }
      if (devActionType == 2) {
        out.opcode.set(data::Operation::SetValue);
      } else {
        out.opcode.set(data::Operation::ForceValue);
      }
      break;
    default:
      return false;
  }

  data::serialiser::fromJson(j, "IRCommandName", out.cmd);
  data::serialiser::fromJson(j, "Delay", out.delayMs);
  data::serialiser::fromJson(j, "StateName", out.stateName); //there are _many_ more than the enum values!
  data::serialiser::fromJson(j, "StateValue", out.value);
  return true;
}

bool document::files::Database::makePickAxes(
    const std::map<std::string, LearnedCommand> &picks, PickAxes &axes,
    const document::Config &config) const
{
  axes.clear();

  for (const auto& [name, raw] : picks) {
    if (raw.timing.timings().empty()) {
      axes.clear();
      return false;
    }

    PickAxe axe;
    axe.button = name;
    axe.raw = raw;
    //learn the command
    auto decoder = binary::codec::Decode(raw.timing, raw.carrier);
    auto &data = decoder.getData();
    if (data.decoded == binary::codec::Status::OK) {
      axe.type = data::Enum<data::CodeType>(data.codeType);
      axe.protocol = config.data().getProtocolCatalogue().get(
          axe.type.get().getQString());
      if (axe.protocol.isEmpty()) {
        axes.clear();
        return false;
      }
      axe.code = binary::codec::encode(0, axe.protocol, data.codeType,
          data.codeString, data.address, data.command, data.data);
      if (!axe.code.isValid()) {
        axes.clear();
        return false;
      }
      emit writeLog(LogLevel::Debug,
          tr("pick: cmd %1 protocol %2").arg(qstr(name)).arg(
              axe.type.get().getQString()), ContentType::PlainText);
    } else {
      axe.type = data::Enum<data::CodeType>(data::CodeType::Proprietary);
    }
    axes.push_back(std::move(axe));
  }
  return true;
}

bool document::files::Database::pickRock(const QString &mnf, const Device &rock,
    const PickAxes &axes, const string &line,
    QList<Database::DeviceKey> &out) const
{
  json j;

  try {
    j = json::parse(line);
  } catch (const json::parse_error &e) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: Json parse error at line %2, byte %3: %4").arg(d.devices).arg(
            rock.line).arg(e.byte).arg(QString(e.what())),
        ContentType::PlainText);
    return false;
  } catch (const json::exception &e) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: Json error at line %2 [%3]: %4").arg(d.devices).arg(
            rock.line).arg(e.id).arg(QString(e.what())),
        ContentType::PlainText);
    return false;
  }

  if ((!j.contains("id")) || !j.at("id").is_number_unsigned()) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: line %2 has no id").arg(d.devices).arg(rock.line),
        ContentType::PlainText);
    return false;
  }

  auto id = j.at("id").get<uint64_t>();
  if (id != rock.id) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: line %2 id mismatch (expected %3, got %4)").arg(d.devices).arg(
            rock.line).arg(rock.id).arg(id), ContentType::PlainText);
    return false;
  }

  try {
    auto res = pickRock(j, axes);
    if (res == true) {
      out.push_back( { mnf, rock.name });
      return true;
    }
  } catch (const json::exception &e) {
    emit writeLog(LogLevel::Debug,
        tr("pick %1: Json error at line %2 [%3]: %4").arg(d.devices).arg(
            rock.line).arg(e.id).arg(QString(e.what())),
        ContentType::PlainText);
  }
  return false;
}

bool document::files::Database::pickRock(const nlohmann::json &rock,
    PickAxes axes) const
{
  if (!rock.contains("commands") || !rock.at("commands").is_array()) {
    return false;
  }

  for (const auto &pebble : rock.at("commands")) {
    auto res = pickPebble(pebble, axes);
    if (res != true) {
      //error or mismatch -- we don't care
      return false;
    }
    if (axes.empty()) {
      //done
      return true;
    }
  }
  //not all axes used up -- mismatch
  return false;
}

bool document::files::Database::pickPebble(const nlohmann::json &pebble,
    PickAxes &axes) const
{
  string protocolName;
  optional<PickAxe> axe;
  binary::TimingStream libTiming;
  uint32_t libClock = 0;

  //plausibility
  if (!pebble.contains("CommandTypeId") || !pebble.contains("ProtocolId")
      || !pebble.at("ProtocolId").is_number_unsigned()
      || !pebble.contains("KeyCode") || !pebble.at("KeyCode").is_string()) {
    emit writeLog(LogLevel::Debug, tr("pick: PROTO data missing/invalid"),
        ContentType::PlainText);
    return true;
  }

  //check if one of our axes can work
  auto button = pebble.at("CommandTypeId").get<string>();
  for (auto i = axes.begin(); i != axes.end(); i++) {
    if (boost::iequals(i->button, button)) {
      axe.emplace(std::move(*i));
      axes.erase(i);
      break;
    }
  }
  if (!axe.has_value()) {
    return true;
  }

  //prepare the data
  auto protocolId = pebble.at("ProtocolId").get<uint32_t>();
  auto protocol = protocolDatabase.getProtocol(protocolId, &protocolName);
  if (protocol.isEmpty()) {
    emit writeLog(LogLevel::Debug,
        tr("pick: PROTO import failed (ID %1: %2)").arg(protocolId).arg(
            protocolDatabase.getErrStr()), ContentType::PlainText);
    return false;
  }
  auto keyCodeStr = pebble.at("KeyCode").get<string>();
  auto code = protocolDatabase.getCode(qstr(keyCodeStr));
  if (!code.isValid(true)) {
    emit writeLog(LogLevel::Debug,
        tr("pick: PROTO code import failed (%1: %2)").arg(qstr(protocolName)).arg(
            protocolDatabase.getErrStr()), ContentType::PlainText);
    return false;
  }

  //use the axe
  auto res = matchProto(protocol, code, *axe, libTiming, libClock);
  if (res == 0) {
    //clear match
    return true;
  } else if (res < 0) {
    //clear mismatch
    return false;
  } else {
    //can't match protocol, check raw timings
    return matchRaw(libTiming, libClock, *axe);
  }
}

int document::files::Database::matchProto(
    const binary::irProto::IrProto &protocol, const binary::irProto::Code &code,
    const PickAxe &axe, binary::TimingStream &timingData,
    uint32_t &libClock) const
{
  // we "learn" the command: serialise and throw the timings at the IR recognition code
  // then check if type and data match what is in axe
  auto binaryData = code.getData(true);
  auto res = protocol.serialiseIrStream(timingData, binaryData);
  if (res == binary::irProto::Status::OK) {
    libClock = static_cast<uint32_t>(protocol.getClock());
    auto decoder = binary::codec::Decode(timingData,
        static_cast<int>(protocol.getClock()));
    auto &data = decoder.getData();
    if (data.decoded == binary::codec::Status::OK) {
      auto type = data::Enum<data::CodeType>(data.codeType);
      if (type.getValue() != axe.type.get().getValue()) {
        //protocol type mismatch
        return -1;
      }
      auto cmpCode = binary::codec::encode(0, axe.protocol, data.codeType,
          data.codeString, data.address, data.command, data.data);
      if (!cmpCode.isValid()) {
        //can't create code
        return -1;
      }
      if (cmpCode.getData() == axe.code.getData()) {
        return 0;
      } else {
        //data mismatch
        return -1;
      }
    } else {
      //protocol is proprietary
      return 1;
    }
  }
  return -1;
}

bool document::files::Database::matchRaw(const binary::TimingStream &libTiming,
    uint32_t libClock, const PickAxe &axe) const
{
  auto libFrame = cropFrame(libTiming);
  auto learnedFrame = cropFrame(axe.raw.timing);
  size_t i = 0;

  if ((libClock != 0) && (axe.raw.carrier != 0)) {
    if (!isWithinTolerance(libClock, axe.raw.carrier, RAW_CLOCK_TOLERANCE)) {
      return false;
    }
  }
  //ignore carrier 0, just continue

  if (libFrame.empty() || (libFrame.size() != learnedFrame.size())) {
    return false;
  }

  for (i = 0; i < libFrame.size(); i++) {
    if (!isWithinTolerance(libFrame[i].mark_us, learnedFrame[i].mark_us,
        RAW_TIMING_TOLERANCE)) {
      return false;
    }
    //the pause of the last block is the frame gap, arbitrary on both sides
    if (i + 1 < libFrame.size()) {
      if (!isWithinTolerance(libFrame[i].pause_us, learnedFrame[i].pause_us,
          RAW_TIMING_TOLERANCE)) {
        return false;
      }
    }
  }
  return true;
}

vector<binary::Block> document::files::Database::cropFrame(
    const binary::TimingStream &stream)
{
  vector<binary::Block> frame;

  for (const auto &block : stream.timings()) {
    frame.push_back(block);
    if (block.pause_us >= RAW_FRAME_GAP_US) {
      break;
    }
  }
  return frame;
}

bool document::files::Database::isWithinTolerance(uint32_t a, uint32_t b,
    double tolerance)
{
  auto diff = std::abs(static_cast<double>(a) - static_cast<double>(b));
  auto reference = static_cast<double>(std::max(a, b));

  return diff <= tolerance * reference;
}

bool files::Database::hasCapability(const nlohmann::json &j,
    Capabilities capability) const
{
  for (const auto &capabilities : j.at("DeviceCapabilitiesWithPriority")) {
    if (!capabilities.contains("DeviceCapability")) {
      continue;
    }

    auto value = capabilities.at("DeviceCapability").get<int>();
    if (value == static_cast<int>(capability)) {
      return true;
    }
  }
  return false;
}

data::DeviceType Database::mapDatabaseDeviceType(
    data::DatabaseDeviceType source)
{
  //lookup table
  switch (source) {
    case data::DatabaseDeviceType::Television:
      return data::DeviceType::Television;
    case data::DatabaseDeviceType::VCR:
      return data::DeviceType::Vcr;
    case data::DatabaseDeviceType::CDPlayer:
      return data::DeviceType::Cd;
    case data::DatabaseDeviceType::DVD:
      return data::DeviceType::DvdCd;
    case data::DatabaseDeviceType::StereoReceiver:
      return data::DeviceType::Receiver;
    case data::DatabaseDeviceType::TapeDeck:
      return data::DeviceType::Cassette;
    case data::DatabaseDeviceType::Projector:
      return data::DeviceType::Projector;
    case data::DatabaseDeviceType::Computer:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::GameConsole:
      return data::DeviceType::GameConsole;
    case data::DatabaseDeviceType::Laptop:
      return data::DeviceType::Laptop;
    case data::DatabaseDeviceType::CDJukebox:
      return data::DeviceType::CdJukebox;
    case data::DatabaseDeviceType::DigitalSetTopBox:
      return data::DeviceType::SetTopBox;
    case data::DatabaseDeviceType::Monitor:
      return data::DeviceType::Monitor;
    case data::DatabaseDeviceType::CableBox:
      return data::DeviceType::CableBox;
    case data::DatabaseDeviceType::TVVCR:
      return data::DeviceType::TvVcr;
    case data::DatabaseDeviceType::Satellite:
      return data::DeviceType::Satellite;
    case data::DatabaseDeviceType::PVR:
      return data::DeviceType::Pvr;
    case data::DatabaseDeviceType::Amplifier:
      return data::DeviceType::Amplifier;
    case data::DatabaseDeviceType::DAT:
      return data::DeviceType::Dat;
    case data::DatabaseDeviceType::MiniSystemCDRadioCassette:
      return data::DeviceType::CdRadioCassette;
    case data::DatabaseDeviceType::MiniSystemDvdCDRadio:
      return data::DeviceType::DvdCdRadio;
    case data::DatabaseDeviceType::GameConsoleWithDvd:
      return data::DeviceType::DvdCdGame;
    case data::DatabaseDeviceType::LightController:
      return data::DeviceType::Light;
    case data::DatabaseDeviceType::DVDVCR:
      return data::DeviceType::DvdVcr;
    case data::DatabaseDeviceType::LaserdiscPlayer:
      return data::DeviceType::Laserdisc;
    case data::DatabaseDeviceType::MinidiscPlayer:
      return data::DeviceType::Minidisc;
    case data::DatabaseDeviceType::AudioVideoSwitch:
      return data::DeviceType::AudioVideoSwitch;
    case data::DatabaseDeviceType::MiniSystemDvdVcrRadio:
      return data::DeviceType::DvdVcrReceiver;
    case data::DatabaseDeviceType::DigitalMusicServer:
      return data::DeviceType::MusicServer;
    case data::DatabaseDeviceType::DVDRecorder:
      return data::DeviceType::DvdRecorder;
    case data::DatabaseDeviceType::MediaCenterPC:
      return data::DeviceType::MediaCenterPC;
    case data::DatabaseDeviceType::RadioTuner:
      return data::DeviceType::RadioTuner;
    case data::DatabaseDeviceType::TVDVD:
      return data::DeviceType::TvDvd;
    case data::DatabaseDeviceType::TVDVDVCR:
      return data::DeviceType::TvDvdVcr;
    case data::DatabaseDeviceType::HomeAppliance:
      return data::DeviceType::HomeAppliance;
    case data::DatabaseDeviceType::ClimateControl:
      return data::DeviceType::ClimateControl;
    case data::DatabaseDeviceType::DVDRVCR:
      return data::DeviceType::DvdrVcr;
    case data::DatabaseDeviceType::TVHDD:
      return data::DeviceType::TvHdd;
    case data::DatabaseDeviceType::TVCamera:
      return data::DeviceType::Television;
    case data::DatabaseDeviceType::AppleTV:
      return data::DeviceType::SetTopBox;
    case data::DatabaseDeviceType::Roku:
      return data::DeviceType::SetTopBox;
    case data::DatabaseDeviceType::AutomationGateway:
      return data::DeviceType::HomeAppliance;
    case data::DatabaseDeviceType::Controller:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::Thermostat:
      return data::DeviceType::ClimateControl;
    case data::DatabaseDeviceType::Camera:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::MediaPlayer:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::Plug:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::Default:
      return data::DeviceType::Computer;
    case data::DatabaseDeviceType::Unknown:
      return data::DeviceType::Computer;
    default:
      return data::DeviceType::Computer;
  }
}

}
}
