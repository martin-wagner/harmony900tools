// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <map>
#include <QMap>
#include <string>

#include "database.h"
#include "jsonProtocols.h"
#include "bin/irProto/file.h"
#include "bin/timing.h"
#include "document/data/items/action.h"
#include "document/data/items/state.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace document
{
namespace files
{

/** reads the catalogue and pulls device/protocol from the device/protocol jsons */
class Database: public QObject
{
  Q_OBJECT

  public:
    struct Device {
      QString name;
      data::Enum<data::DatabaseDeviceType> type = data::DatabaseDeviceType::Unknown;
      uint64_t id;
      uint64_t line;
    };

    /** identifies one device in the database */
    struct DeviceKey {
      QString manufacturerName;
      QString deviceName;

      bool isEmpty() const { return manufacturerName.isEmpty() || deviceName.isEmpty(); }
    };

    /** one learned ir command */
    struct LearnedCommand {
      binary::TimingStream timing;
      uint32_t carrier = 0;
    };

    //just assumptions...
    static constexpr int MIN_INPUT_DELAY_MS = 100;
    static constexpr int MIN_POWER_DELAY_MS = 1000;
    static constexpr int MIN_INTERNAL_DELAY_MS = 100;

    //raw matching fallback (pickaxe)
    static constexpr double RAW_CLOCK_TOLERANCE = 0.1;
    static constexpr double RAW_TIMING_TOLERANCE = 0.2;
    static constexpr uint32_t RAW_FRAME_GAP_US = 20000;

  public:
    Database(QObject *parent = nullptr);

    /** parse files */
    bool setDatabase(const DatabasePaths &paths);

    /** how many devices the database contains */
    uint64_t getDeviceCount() const { return deviceCount; };

    /**
     * find a manufacturer.
     *
     * substr is stripped of everything not a...z/0...9
     */
    QStringList findManufacturers(const QString &substr) const;

    /**
     * find a device.
     *
     * substr is stripped of everything not a...z/0...9
     * manufacturerName only valid when one match is found
     */
    QStringList findDevices(const QString &substr, QString *manufacturerName = nullptr) const;

    /**
     * find a device.
     *
     * manufacturer must match the list. then substr is stripped of everything
     * not a...z/0...9.
     */
    QStringList findDevices(const QString &manufacturerName, const QString &substr) const;

    /** get info to exactly one device. if not found ret.device.name is empty */
    Device getDeviceInfo(const QString &manufacturerName, const QString &deviceName) const;

    /** import exactly one device
     *
     * @remark as long as something valid is found, an import is done. the
     * method prefers an incomplete import over nothing
     *
     * @param tryConvertProtocol tries to convert the proprietary protocols
     * to one of ours, so edting will be possible
     * @return false something didn't import properly
     */
    bool importDevice(const QString &manufacturerName, const QString &deviceName, document::Config &config, bool tryConvertProtocol = true) const;

    /** import for exactly one device
     *
     * @remark as long as something valid is found, an import is done. the
     * method prefers an incomplete import over nothing
     *
     * @param tryConvertProtocol tries to convert the proprietary protocols
     * to one of ours, so edting will be possible
     * @return false something didn't import properly
     */
    bool importDevice(const Device &source, document::Config &config, bool tryConvertProtocol = true) const;

    /**
     * pickaxe search: finds the devices whose commands match the learned
     * commands.
     *
     * @remark BLOCKING, call it from a worker thread. emits pickaxeProgress
     * from the calling thread.
     *
     * @param mountain devices to check. key is the manufacturer, value the
     * devices of it to check. an empty list checks all devices of the
     * manufacturer
     * @param picks learned commands, key is the HardButtons string
     * (additionally "Power Toggle", which is not part of the enum)
     * @return the devices that match
     */
    QList<DeviceKey> pickaxe(const QMap<QString, QStringList> &mountain, const std::map<std::string, LearnedCommand> &picks, const document::Config &config) const;

    /** asks a running pickaxe() to stop and return
     * the matches found so far */
    void abortPickaxe() const { pickaxeAbort = true; };

  signals:
    /** pickaxe progress, checked of total devices */
    void pickaxeProgress(int checked, int total) const;

    void writeLog(LogLevel level, const QString &message, ContentType contentType) const;
    void writeMsg(const QString &message) const;

  protected:

    struct Manufacturer {
      QString name;
      std::unordered_map<QString, Device> devices;
    };

  protected:
    DatabasePaths d;

    uint64_t deviceCount;
    //lowercase/stripped mnf name / devices
    std::unordered_map<QString, Manufacturer> db;

    ProtocolDatabase protocolDatabase;

    /** set by abortPickaxe(), checked by pickaxe() */
    mutable bool pickaxeAbort = false;

  private:
    struct PickAxe {
      std::string button;
      //raw
      LearnedCommand raw;
      //learned
      data::PropertyEnum<data::CodeType> type {data::CodeType::None} ;
      binary::irProto::IrProto protocol;
      binary::irProto::Code code;
    };
    using PickAxes = std::vector<PickAxe>;

  private:
    //ai did some guessing...
    enum class Capabilities
    {
      IS_MANUAL_POWER = 1,    //maybe?
      IS_DISPLAY = 2,
      HAS_TUNER_INPUT = 3,
      IS_SOURCE = 5,          //maybe?
      HAS_MEDIA = 6,          //maybe?
      IS_SINK = 8,            //maybe?
    };

  private:
    void clear();
    static QString normaliseKey(const QString &s);
    bool importDevice(const nlohmann::json &j, document::Config &config, bool tryConvertProtocol) const;
    bool commands(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool tryConvertProtocol) const;
    bool command(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool tryConvertProtocol) const;
    bool softButton(const nlohmann::json &j, const std::string &type, data::item::Device &device) const;
    bool hardButton(const nlohmann::json &j, const std::string &type, data::item::Device &device) const;
    void detectDeviceFeatures(const nlohmann::json &j, bool &hasChannelTuningFeature, bool &hasInputFeature, bool &hasPowerFeature, bool &hasInternalStateFeature, bool &hasOutputFeature) const;
    const nlohmann::json &getFeature(const nlohmann::json &j, const std::string &type, int index = 0) const;
    bool readChannelTuningFeature(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool hasFeature) const;
    bool readInputFeature(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool hasFeature) const;
    bool readPowerFeature(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool hasFeature) const;
    bool readInternalStateFeatures(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool hasFeature) const;
    bool readInternalStateFeature(const nlohmann::json &j, data::item::Device &device, document::Config &config) const;
    bool readOutputFeature(const nlohmann::json &j, data::item::Device &device, document::Config &config, bool hasFeature) const;
    bool readStateMachine(const std::string &keyArray, const std::string &keyName, const nlohmann::json &j, data::item::StateMachine &sm, data::ActionType discreteActionType) const;
    bool checkReadActionSequences(const std::string &key, const nlohmann::json &j, data::item::DeviceAction &out) const;
    bool readActionSequences(const nlohmann::json &j, data::item::DeviceAction &out) const;
    bool readActionSequence(const nlohmann::json &j, data::item::SequenceItem &out) const;

    bool makePickAxes(const std::map<std::string, LearnedCommand> &picks, PickAxes &axes, const document::Config &config) const;
    bool pickRock(const QString &mnf, const Device &rock, const PickAxes &axes, const std::string &line, QList<DeviceKey> &out) const;
    bool pickRock(const nlohmann::json &rock, PickAxes axes) const;
    bool pickPebble(const nlohmann::json &pebble, PickAxes &axes) const;
    int matchProto(const binary::irProto::IrProto &protocol, const binary::irProto::Code &code, const PickAxe &axe, binary::TimingStream &libTiming, uint32_t &libClock) const;
    bool matchRaw(const binary::TimingStream &libTiming, uint32_t libClock, const PickAxe &axe) const;
    static std::vector<binary::Block> cropFrame(const binary::TimingStream &stream);
    static bool isWithinTolerance(uint32_t a, uint32_t b, double tolerance);

    bool hasCapability(const nlohmann::json &j, Capabilities capability) const;
    static data::DeviceType mapDatabaseDeviceType(data::DatabaseDeviceType source);


};

}
}
