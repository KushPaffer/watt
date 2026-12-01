#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "appusage.h"
#include "nasmonitor.h"
#include "battery.h"
#include "sysmonitor.h"
#include "theme.h"
#include "translator.h"

class WattTests : public QObject {
    Q_OBJECT

private slots:
    void parsesChargeTypes()
    {
        const auto types = Battery::parseChargeTypes("Fast Standard [Long_Life]\n");
        QCOMPARE(types.first, QStringList({"Fast", "Standard", "Long_Life"}));
        QCOMPARE(types.second, QString("Long_Life"));
        QCOMPARE(Battery::limitFor("Long_Life"), 80);
        QCOMPARE(Battery::limitFor("Standard"), 100);
    }

    void readsBattery()
    {
        QTemporaryDir dir;
        fakeBattery(dir.path(), "Discharging");
        Battery battery(dir.path() + "/BAT0", dir.path() + "/ADP0", false);
        QVERIFY(battery.present());
        QCOMPARE(battery.percent(), 47);
        QCOMPARE(battery.chargeMode(), QString("Long_Life"));
        QCOMPARE(battery.limitPercent(), 80);
        QVERIFY(qAbs(battery.powerW() - 8.0) < 0.001);
        QVERIFY(qAbs(battery.health() - 103.3) < 0.1);
        QCOMPARE(battery.cycles(), 3);
        QVERIFY(!battery.acOnline());
        QCOMPARE(battery.minutesRemaining(), 300); // 40 Wh at 8 W
    }

    void estimatesChargingTowardTheLimit()
    {
        // 40 of 80 Wh, charging at 16 W toward 80 % (64 Wh): 24 Wh, 90 min.
        QCOMPARE(Battery::estimateMinutes("Charging", 40, 80, 16, 80), 90);
        QCOMPARE(Battery::estimateMinutes("Charging", 70, 80, 16, 80), -1);
        QCOMPARE(Battery::estimateMinutes("Not charging", 40, 80, 0, 80), -1);
    }

    void setsChargeModeWhenWritable()
    {
        QTemporaryDir dir;
        fakeBattery(dir.path(), "Charging");
        Battery battery(dir.path() + "/BAT0", {}, false);
        battery.setChargeMode("Standard");
        // A plain file takes the word as written; the kernel would re-mark it.
        QCOMPARE(read(dir.path() + "/BAT0/charge_types").trimmed(), QByteArray("Standard"));
        QVERIFY(battery.error().isEmpty());
    }

    void refusesUnknownChargeMode()
    {
        QTemporaryDir dir;
        fakeBattery(dir.path(), "Charging");
        Battery battery(dir.path() + "/BAT0", {}, false);
        battery.setChargeMode("Bogus");
        QVERIFY(!battery.error().isEmpty());
        QCOMPARE(read(dir.path() + "/BAT0/charge_types").trimmed(), QByteArray("Fast Standard [Long_Life]"));
    }

    void cpuLoadBetweenSamples()
    {
        // 100 jiffies passed, 25 of them idle or waiting.
        const double load = SystemMonitor::cpuLoad("cpu  100 0 100 700 100 0 0 0 0 0",
                                                   "cpu  150 0 125 720 105 0 0 0 0 0");
        QCOMPARE(load, 75.0);
        QCOMPARE(SystemMonitor::cpuLoad("", "cpu 1 2 3 4 5 6 7 8"), 0.0);
    }

    void readsSystemSensors()
    {
        QTemporaryDir dir;
        const QString proc = dir.path() + "/proc", sys = dir.path() + "/sys";
        write(proc + "/stat", "cpu  100 0 100 700 100 0 0 0 0 0\n");
        write(proc + "/meminfo", "MemTotal: 8388608 kB\nMemAvailable: 4194304 kB\n");
        write(sys + "/class/hwmon/hwmon0/name", "k10temp\n");
        write(sys + "/class/hwmon/hwmon0/temp1_input", "45000\n");
        write(sys + "/class/drm/card1/device/gpu_busy_percent", "12\n");
        write(sys + "/class/drm/card1/device/hwmon/hwmon4/power1_input", "5223000\n");
        write(sys + "/class/hwmon/hwmon3/name", "nvme\n");
        write(sys + "/class/hwmon/hwmon3/temp1_input", "38850\n");
        SystemMonitor monitor(proc, sys, dir.path());
        QCOMPARE(monitor.cpuTemp(), 45.0);
        QCOMPARE(monitor.memTotalGB(), 8.0);
        QCOMPARE(monitor.memUsedGB(), 4.0);
        QCOMPARE(monitor.gpu(), 12.0);
        QVERIFY(qAbs(monitor.chipW() - 5.223) < 0.001);
        QCOMPARE(monitor.diskTemp(), 38.85);
        QVERIFY(monitor.diskTotalGB() > 0);
        QVERIFY(monitor.diskUsedGB() <= monitor.diskTotalGB());
    }

    void parsesProcStat()
    {
        AppUsage::ProcStat stat;
        QVERIFY(AppUsage::parseStat("1234 (Web Content) S 1000 1 1 0 -1 4194560 0 0 0 0 250 50 0 0 20 0 1 0", &stat));
        QCOMPARE(stat.comm, QString("Web Content"));
        QCOMPARE(stat.ppid, qint64(1000));
        QCOMPARE(stat.ticks, quint64(300));
        QVERIFY(!stat.kernel);
        QVERIFY(AppUsage::parseStat("2 (kthreadd) S 0 0 0 0 -1 2129984 0 0 0 0 1 2 0 0 20 0 1 0", &stat));
        QVERIFY(stat.kernel);
        QVERIFY(!AppUsage::parseStat("garbage", &stat));
    }

    void parsesFdinfo()
    {
        qint64 client = 0;
        quint64 ns = 0;
        QVERIFY(AppUsage::parseFdinfo("pos:\t0\ndrm-driver:\tamdgpu\ndrm-client-id:\t7\n"
                                      "drm-engine-gfx:\t4739091876 ns\ndrm-engine-compute:\t25 ns\n", &client, &ns));
        QCOMPARE(client, qint64(7));
        QCOMPARE(ns, quint64(4739091876));
        QVERIFY(!AppUsage::parseFdinfo("pos:\t0\nflags:\t02\n", &client, &ns));
    }

    void splitsPowerByWeight()
    {
        const auto watts = AppUsage::attribute({{"game", 3}, {"browser", 1}, {"idle", 0}}, 8);
        QCOMPARE(watts.value("game"), 6.0);
        QCOMPARE(watts.value("browser"), 2.0);
        QVERIFY(!watts.contains("idle"));
        QVERIFY(AppUsage::attribute({{"a", 1}}, 0).isEmpty());
    }

    void findsNasSharesInFstab()
    {
        const auto shares = NasMonitor::parseFstab(
            "UUID=abc / btrfs rw 0 0\n"
            "# 10.0.0.9:/old /mnt/old nfs defaults 0 0\n"
            "192.168.2.143:/volume1/images /home/u/NAS/images nfs _netdev,noauto 0 0\n"
            "192.168.2.143:/volume1/my\\040films /home/u/NAS/my\\040films nfs4 _netdev 0 0\n"
            "//10.0.0.5/other /mnt/other cifs guest 0 0\n");
        QCOMPARE(shares.size(), 2);
        QCOMPARE(shares[0].host, QString("192.168.2.143"));
        QCOMPARE(shares[1].target, QString("/home/u/NAS/my films"));
        QVERIFY(NasMonitor::parseFstab("UUID=abc / btrfs rw 0 0\n").isEmpty());
    }

    void unmountedSharesAreOffline()
    {
        // A plain directory is not a mount of its own, so nothing is counted.
        QTemporaryDir dir;
        const auto pool = NasMonitor::measure({dir.path(), dir.path() + "/missing"});
        QVERIFY(!pool.online);
        QCOMPARE(pool.totalBytes, 0.0);
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");
        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void germanCatalogCoversTheWindow()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "de\n");
        Translator translator(dir.path() + "/language", ":/i18n");
        QCOMPARE(translator.translate("Main", "Charge limit"), QString("Ladegrenze"));
    }

    void translatorPicksPluralForms()
    {
        QCOMPARE(Translator::pluralCategory("ru", 22), QString("few"));
        QCOMPARE(Translator::pluralCategory("de", 1), QString("one"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    static void fakeBattery(const QString &root, const QByteArray &status)
    {
        const QString bat = root + "/BAT0";
        write(bat + "/type", "Battery\n");
        write(bat + "/present", "1\n");
        write(bat + "/capacity", "47\n");
        write(bat + "/status", status + "\n");
        write(bat + "/energy_now", "40000000\n");
        write(bat + "/energy_full", "86770000\n");
        write(bat + "/energy_full_design", "84000000\n");
        write(bat + "/power_now", "8000000\n");
        write(bat + "/voltage_now", "15487000\n");
        write(bat + "/cycle_count", "3\n");
        write(bat + "/charge_types", "Fast Standard [Long_Life]\n");
        write(root + "/ADP0/type", "Mains\n");
        write(root + "/ADP0/online", "0\n");
    }
};

QTEST_MAIN(WattTests)
#include "watt_tests.moc"
