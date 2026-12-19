// SPDX-License-Identifier: LGPL-2.1-or-later

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "document/data/catalogue.h"
#include "document/data/data.h"
#include "document/files/types/h900.h"
#include "lib/undo.h"

// Sanitised config test files live next to this test in testdata/.
// They are mandatory: the test fails when they are missing.
#ifndef SAMPLE_TESTDATA_DIR
#define SAMPLE_TESTDATA_DIR "testdata"
#endif

using document::data::CmdCatalogue;
using document::data::ConfigData;
using document::data::item::Device;
using document::files::H900userconfig;
using lib::UndoStack;

namespace {

/** semantic stream equality: same clock period and identical serialised words */
bool streamsEqual(const binary::ssIr::SerialStreamIr &a, const binary::ssIr::SerialStreamIr &b)
{
  return a.getClockPeriod() == b.getClockPeriod() && a.serialise() == b.serialise();
}

void compareCommands(const Device &original, const Device &reimported, const QString &context)
{
  const auto &rawOriginal = original.getIrCommands().getRawCommands();
  const auto &rawReimported = reimported.getIrCommands().getRawCommands();
  EXPECT_EQ(rawOriginal.size(), rawReimported.size()) << context.toStdString();
  for (size_t i = 0; i < std::min(rawOriginal.size(), rawReimported.size()); i++) {
    EXPECT_EQ(rawOriginal[i].name.get(), rawReimported[i].name.get())
        << context.toStdString() << " raw command name at index " << i;
    EXPECT_TRUE(streamsEqual(rawOriginal[i].stream, rawReimported[i].stream))
        << context.toStdString() << " raw stream at index " << i;
  }

  const auto &protoOriginal = original.getIrCommands().getProtoCommands();
  const auto &protoReimported = reimported.getIrCommands().getProtoCommands();
  EXPECT_EQ(protoOriginal.size(), protoReimported.size()) << context.toStdString();
  for (size_t i = 0; i < std::min(protoOriginal.size(), protoReimported.size()); i++) {
    const auto &a = protoOriginal[i];
    const auto &b = protoReimported[i];
    EXPECT_EQ(a.name.get(), b.name.get())
        << context.toStdString() << " proto command name at index " << i;
    EXPECT_EQ(a.protocolIndex.get(), b.protocolIndex.get())
        << context.toStdString() << " protocol index at index " << i;
    EXPECT_EQ(static_cast<int>(a.codeType.get().getValue()),
              static_cast<int>(b.codeType.get().getValue()))
        << context.toStdString() << " code type at index " << i;
    EXPECT_EQ(a.irAddress.get(), b.irAddress.get())
        << context.toStdString() << " ir address at index " << i;
    EXPECT_EQ(a.irCommand.get(), b.irCommand.get())
        << context.toStdString() << " ir command at index " << i;
    EXPECT_EQ(a.irBitData.get(), b.irBitData.get())
        << context.toStdString() << " ir bit data at index " << i;
  }
}

void compareDevices(const ConfigData &original, const ConfigData &reimported,
                    const QString &context)
{
  EXPECT_EQ(original.getDevices().size(), reimported.getDevices().size())
      << context.toStdString();
  for (size_t i = 0; i < std::min(original.getDevices().size(),
                                 reimported.getDevices().size()); i++) {
    const auto &a = original.getDevices()[i];
    const auto &b = reimported.getDevices()[i];
    EXPECT_EQ(a.getId(), b.getId()) << context.toStdString() << " device id at index " << i;
    EXPECT_EQ(a.label.get(), b.label.get())
        << context.toStdString() << " device label at index " << i;
    EXPECT_EQ(static_cast<int>(a.type.get().getValue()),
              static_cast<int>(b.type.get().getValue()))
        << context.toStdString() << " device type at index " << i;
    compareCommands(a, b,
                    context + QString(" device '%1'").arg(QString::fromStdString(a.label.get())));
  }
}

void compareActivities(const ConfigData &original, const ConfigData &reimported,
                       const QString &context)
{
  EXPECT_EQ(original.getActivities().size(), reimported.getActivities().size())
      << context.toStdString();
  for (size_t i = 0; i < std::min(original.getActivities().size(),
                                 reimported.getActivities().size()); i++) {
    const auto &a = original.getActivities()[i];
    const auto &b = reimported.getActivities()[i];
    EXPECT_EQ(a.getId(), b.getId()) << context.toStdString() << " activity id at index " << i;
    EXPECT_EQ(a.label.get(), b.label.get())
        << context.toStdString() << " activity label at index " << i;
  }
}

/** import a sample, export it, re-import the export and compare semantically */
void runRoundTrip(const QString &sampleDir)
{
  const QString userConfigXml = sampleDir + "/userconfig/UserConfiguration.xml";
  ASSERT_TRUE(QFile::exists(userConfigXml))
      << "test data missing (mandatory): " << userConfigXml.toStdString();
  ASSERT_TRUE(QFile::exists(sampleDir + "/userconfig/IrProto.bin"))
      << "test data missing (mandatory): " << sampleDir.toStdString() << "/userconfig/IrProto.bin";
  ASSERT_TRUE(QFile::exists(sampleDir + "/userconfig/SsIr.bin"))
      << "test data missing (mandatory): " << sampleDir.toStdString() << "/userconfig/SsIr.bin";

  ConfigData imported;
  UndoStack undoImport;
  CmdCatalogue worker(imported, undoImport);
  H900userconfig reader(sampleDir);
  ASSERT_TRUE(reader.read(&imported, &worker))
      << "import failed: " << sampleDir.toStdString();
  EXPECT_FALSE(imported.getDevices().empty())
      << "sample imported no devices: " << sampleDir.toStdString();

  QTemporaryDir outDir;
  ASSERT_TRUE(outDir.isValid());
  H900userconfig writer(outDir.path());
  ASSERT_TRUE(writer.dump(&imported)) << "export failed for " << sampleDir.toStdString();

  ConfigData reimported;
  UndoStack undoReimport;
  CmdCatalogue worker2(reimported, undoReimport);
  H900userconfig reader2(outDir.path());
  ASSERT_TRUE(reader2.read(&reimported, &worker2))
      << "re-import of own export failed: " << sampleDir.toStdString();

  const auto &libOriginal = imported.getProtocolLib();
  const auto &libReimported = reimported.getProtocolLib();
  EXPECT_EQ(libOriginal.getProtocolCount(), libReimported.getProtocolCount())
      << "protocol count changed: " << sampleDir.toStdString();
  for (int i = 0; i < std::min(libOriginal.getProtocolCount(), libReimported.getProtocolCount()); i++) {
    EXPECT_EQ(libOriginal.accessProtocol(i).getSectionCount(),
              libReimported.accessProtocol(i).getSectionCount())
        << "protocol section count changed at index " << i << ": " << sampleDir.toStdString();
    EXPECT_EQ(libOriginal.accessProtocol(i).getClockPeriod(),
              libReimported.accessProtocol(i).getClockPeriod())
        << "protocol clock period changed at index " << i << ": " << sampleDir.toStdString();
  }

  compareDevices(imported, reimported, sampleDir);
  compareActivities(imported, reimported, sampleDir);
}

}

TEST(H900RoundTrip, Sample1)
{
  runRoundTrip(QString(SAMPLE_TESTDATA_DIR "/config1"));
}

TEST(H900RoundTrip, Sample2)
{
  runRoundTrip(QString(SAMPLE_TESTDATA_DIR "/config2"));
}

TEST(H900RoundTrip, Sample3)
{
  runRoundTrip(QString(SAMPLE_TESTDATA_DIR "/config3"));
}
