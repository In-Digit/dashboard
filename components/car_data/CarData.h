#ifndef CAR_DATA_H
#define CAR_DATA_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 *                              ЗНАЧЕНИЯ ПО УМОЛЧАНИЮ
 * ========================================================================== */

#define COLOR_CYAN    0x00f3ff
#define COLOR_ORANGE  0xff7800
#define COLOR_RED     0xff3333
#define COLOR_GREEN   0x00ff00
#define COLOR_BLUE    0x0000ff
#define COLOR_YELLOW  0xffff00

#define FUEL_RED_THRESHOLD       5
#define FUEL_YELLOW_THRESHOLD   10
#define BATT_LOW_THRESHOLD      10.5f
#define BATT_HIGH_THRESHOLD     14.7f
#define TEMP_COLD               85
#define TEMP_NORMAL             98
#define TEMP_WARM              103
#define TEMP_HOT               110
#define SPEED_LOW               20
#define SPEED_MID_LOW           35
#define SPEED_MID_HIGH          40
#define SPEED_HIGH_LOW          55
#define SPEED_HIGH_HIGH         60
#define SPEED_VHIGH_LOW        110
#define SPEED_VHIGH_HIGH       130
#define RPM_BLUE_MAX           650
#define RPM_CYAN_MAX          2700
#define RPM_YELLOW_MAX        3300
#define LPH_BLUE_MAX             5
#define LPH_CYAN_MAX            10
#define LPH_YELLOW_MAX          20

#define FUEL_MIN     0
#define FUEL_MAX    50
#define FUEL_STEP    1
#define RANGE_MIN    0
#define RANGE_MAX  500
#define RANGE_STEP   1
#define BATT_MIN     7.0f
#define BATT_MAX    16.5f
#define BATT_STEP    0.1f
#define TEMP_MIN   -30
#define TEMP_MAX   130
#define TEMP_STEP    1
#define SPEED_MIN    0
#define SPEED_MAX  220
#define SPEED_STEP   1
#define RPM_MIN      0
#define RPM_MAX   7000
#define RPM_STEP     1
#define TRIPM_MIN    0
#define TRIPM_MAX 3000
#define TRIPM_STEP   1
#define LPH_MIN      0
#define LPH_MAX     30
#define LPH_STEP     0.1f

#define FUEL_CALIB_NONE            0x00
#define FUEL_CALIB_NO_FIRST_FULL   0x01
#define FUEL_CALIB_ACCUMULATING    0x02
#define FUEL_CALIB_DONE            0x04
#define FUEL_CALIB_LIMITED         0x08

typedef struct {
    uint32_t start_time;
    uint8_t  status;
    uint32_t duration_sec;
    uint32_t pause_sec;
    uint16_t pause_count;
    uint32_t distance_m;
    uint16_t fuel_x100;
    uint16_t max_speed;
    uint16_t max_lph_x100;
    uint32_t warmup_sec;
    uint16_t avg_throttle_rel_x100;
    uint16_t max_throttle_rel;
    uint16_t aggressive_count;
    uint16_t full_throttle_count;
    uint32_t moving_time_sec;
    bool     valid;
} TripStats;

typedef struct {
    uint32_t date;
    uint8_t  valid_flag;
    uint32_t engine_sec;
    uint32_t distance_m;
    uint16_t fuel_x100;
    uint16_t max_speed;
    uint16_t max_lph_x100;
    uint32_t first_start_time;
    uint32_t last_stop_time;
    uint8_t  trip_count;
    uint8_t  drive_count;
    uint16_t avg_throttle_rel_x100;
    uint16_t max_throttle_rel;
    uint32_t warmup_sec;
    uint16_t aggressive_count;
    uint16_t full_throttle_count;
    uint32_t moving_time_sec;
    bool     valid;
} DayStats;

typedef struct {
    uint32_t timestamp;
    float    liters;
    float    price;
    uint32_t odo_km;
    float    cost;
    bool     calibration;
} RefuelRecord;

typedef struct {
    uint32_t start_time;
    uint32_t end_time;
    uint32_t duration_sec;
    uint32_t distance_m;
    uint16_t fuel_x100;
    uint16_t max_speed;
    uint16_t max_lph_x100;
    uint16_t avg_throttle_rel_x100;
    uint16_t max_throttle_rel;
    uint16_t aggressive_count;
    uint16_t full_throttle_count;
    uint32_t warmup_sec;
    uint32_t moving_time_sec;
    bool     valid;
} DriveCycle;

typedef struct {
    uint32_t colorCyan;
    uint32_t colorOrange;
    uint32_t colorRed;
    uint32_t colorGreen;
    uint32_t colorBlue;
    uint32_t colorYellow;

    uint8_t  fuelRedThreshold;
    uint8_t  fuelYellowThreshold;
    float    battLowThreshold;
    float    battHighThreshold;
    int8_t   tempCold;
    int8_t   tempNormal;
    int8_t   tempWarm;
    int8_t   tempHot;
    uint8_t  speedLow;
    uint8_t  speedMidLow;
    uint8_t  speedMidHigh;
    uint8_t  speedHighLow;
    uint8_t  speedHighHigh;
    uint8_t  speedVHighLow;
    uint8_t  speedVHighHigh;
    uint16_t rpmBlueMax;
    uint16_t rpmCyanMax;
    uint16_t rpmYellowMax;
    uint8_t  lphBlueMax;
    uint8_t  lphCyanMax;
    uint8_t  lphYellowMax;

    int   fuelMin;
    int   fuelMax;
    int   fuelStep;
    int   rangeMin;
    int   rangeMax;
    int   rangeStep;
    float battMin;
    float battMax;
    float battStep;
    int   tempMin;
    int   tempMax;
    int   tempStep;
    int   speedMin;
    int   speedMax;
    int   speedStep;
    int   rpmMin;
    int   rpmMax;
    int   rpmStep;
    int   tripMMin;
    int   tripMMax;
    int   tripMStep;
    int   lphMin;
    int   lphMax;
    float lphStep;

    float    mafValue;
    int      speedValue;
    int      rpmValue;
    int      tempValue;
    float    batValue;
    float    intakeTemp;
    float    loadValue;
    float    throttlePos;
    float    stft;
    float    ltft;
    float    fuelPressure;

    bool mafDirty;
    bool speedDirty;
    bool rpmDirty;
    bool tempDirty;
    bool batDirty;
    bool intakeTempDirty;
    bool loadDirty;
    bool throttleDirty;
    bool stftDirty;
    bool ltftDirty;
    bool fuelPressureDirty;
    float    l100kmValue;
    bool     l100kmDirty;

    float    lphValue;
    float    fuelValue;
    int      rangeValue;
    uint32_t odoKm;
    uint32_t tripValue;
    uint32_t tripPauseValue;
    float    tripDistanceKm;
    float    tripMValue;
    bool     tripState;
    float    tripFuelUsed;

    bool lphDirty;
    bool fuelDirty;
    bool rangeDirty;
    bool odoDirty;
    bool tripTimeDirty;
    bool tripPauseDirty;
    bool tripDistDirty;
    bool tripCostDirty;
    bool tripStateDirty;
    bool tripFuelDirty;

    float    fuelPrice;
    float    fuelCalibrationFactor;
    uint32_t fuelManualSetTimeMs;
    uint8_t  fuel_calib_flags;
    uint32_t lastFullOdoKm;
    float    totalRefuelSinceLastFull;
    float    calculatedFuelSinceLastFull;
    bool     hasFirstFullTank;
    uint32_t initialOdoKm;
    float    initialFuel;
    bool     calibrationNeeded;

    uint16_t tripAutoStopTimeout;
    uint32_t lastManualStopTime;
    uint16_t sleepTimeout;

    float    ntcHeaterOut;
    float    ntcCabin;
    float    ntcDriverFeet;
    float    ntcPassengerFeet;
    float    ntcTrunk;
    float    ntcCabinCenter;

    bool ntcHeaterOutDirty;
    bool ntcCabinDirty;
    bool ntcDriverFeetDirty;
    bool ntcPassengerFeetDirty;
    bool ntcTrunkDirty;
    bool ntcCabinCenterDirty;

    uint8_t fanCurrentPWM1;
    uint8_t fanCurrentPWM2;
    uint8_t climateCurrentPWM;
    uint8_t trunkFanPWM;
    uint8_t damperPosition;
    uint8_t airDirection;

    bool fan1Dirty;
    bool fan2Dirty;
    bool heaterDirty;
    bool trunkFanDirty;
    bool damperDirty;
    bool airDirDirty;

    bool    fanAutoMode;
    bool    climateAutoMode;
    bool    damperAutoMode;
    uint8_t fanManualPWM;
    uint8_t climateManualPWM;

    bool fanModeDirty;
    bool climateModeDirty;
    bool damperModeDirty;

    float   arduino_coolant_temp;
    bool    arduino_coolant_dirty;
    uint8_t arduino_fan_mode;
    bool    arduino_mode_from_screen;

    float   arduino_temp_offset;
    bool    arduino_offset_received;
    bool    arduino_offset_pending;

    float   climate_target_temp;
    float   cabin_temp;
    uint8_t heater_pwm;
    bool    climate_target_dirty;
    bool    cabin_temp_dirty;
    bool    heater_pwm_dirty;

    char wifiSsid1[33];
    char wifiPass1[65];
    char wifiSsid2[33];
    char wifiPass2[65];
    char wifiSsid3[33];
    char wifiPass3[65];
    char apSsid[33];
    char apPass[65];

    char btName[33];
    char btMac[19];
    char btPin[7];

    float   fanSetpoint;
    float   fanKp;
    float   fanKi;
    float   fanKd;

    float   climateSetpoint;

    bool obdConnected;
    bool wifiConnected;
    int8_t wifiRSSI;
    bool wifiRSSIDirty;
    bool uartArduinoAlive;
    bool uartEsp32Alive;

    bool internetAvailable;
    bool internetDirty;

    bool apiRequestPending;
    uint8_t apiRequestId;
    bool apiResponseValid;

    uint16_t activePresetId;
    bool presetPending;

    uint32_t systemTime;
    uint32_t lastObdUpdate;
    uint32_t lastPresetUpdate;
    uint32_t lastApiResponse;

    bool configDirty;
    bool requestConfigSync;

    uint16_t screensaver_timeout_sec;

    TripStats lastTripStats;
    bool trip_stats_pending;

    DayStats lastDayStats;
    bool day_stats_pending;
    bool day_requested_today;

    RefuelRecord lastRefuel;

    struct {
        TripStats data;
        uint8_t   expected_count;
        uint8_t   received_count;
        bool      active;
    } trip_rx;

    struct {
        DayStats data;
        uint8_t  expected_count;
        uint8_t  received_count;
        bool     active;
    } day_rx;

    DriveCycle receivedDriveCycles[15];
    uint8_t    receivedDriveCycleCount;
    bool       drive_cycles_rx_active;
    bool       drive_cycles_pending;

    bool time_synced;
    bool time_received_this_boot;

    uint8_t  backlight_brightness;
    uint8_t  light_threshold_dark;
    uint8_t  light_threshold_bright;
    uint8_t  backlight_min_brightness;
    uint8_t  ambient_light_pct;
    uint8_t  ambient_light_synth;
    uint16_t ambient_light_raw;

    uint8_t  bg_theme;

    bool time_set_manually;

    int last_valid_coolant_temp;

    uint32_t color_tone_neutral;
    uint32_t color_tone_funny;
    uint32_t color_tone_serious;

    float accel_x;
    float accel_y;
    float accel_z;
    float gyro_x;
    float gyro_y;
    float gyro_z;
    int8_t tilt_roll;
    int8_t tilt_pitch;
    uint8_t calib_status;

    bool accelDirty;
    bool gyroDirty;
    bool tiltDirty;

    float max_pos_accel_g;
    float max_neg_accel_g;

    uint8_t climateCalibStartPoint;
    uint8_t climateCalibStopPoint;
    uint8_t climateCalibNoiseLow;
    uint8_t climateCalibNoiseHigh;

    bool trip_force_active;

    double gps_lat;
    double gps_lon;
    float  gps_speed;
    uint8_t gps_satellites;
    bool   gps_valid;
    char   gps_last_nmea[96];
    #define GPS_NMEA_BUF_SIZE 10
    char   gps_nmea_buf[GPS_NMEA_BUF_SIZE][96];
    uint8_t gps_nmea_buf_idx;
    uint8_t gps_nmea_buf_count;

    int   gw_rx_pin;
    int   gw_tx_pin;
    int   gw_baud_rate;
    bool  gw_configured;

    int   arduino_rx_pin;
    int   arduino_tx_pin;
    int   arduino_baud_rate;
    bool  arduino_configured;

    int   gps_rx_pin;
    int   gps_tx_pin;
    int   gps_baud_rate;
    bool  gps_configured;

    bool climate_target_pending;
    bool heater_pwm_pending;
    bool climate_auto_pending;
    uint8_t climate_auto_value;

    uint32_t odoManualSetTimeMs;
    uint8_t  day_max_speed;
    uint8_t  day_avg_speed;
    uint16_t day_avg_consumption_x10;
    bool     day_stats_valid;

    bool trip_active;
    bool force_trip_active;
    uint32_t trip_start_time;
    uint32_t trip_elapsed_sec;
    uint32_t trip_pause_sec;
    uint32_t trip_distance_m;
    float    trip_fuel_liters;
    uint8_t  trip_max_speed;
    uint16_t trip_max_lph_x10;
    uint16_t trip_aggressive_count;
    uint16_t trip_full_throttle_count;
    uint32_t trip_moving_sec;
    bool     trip_auto_stop_enabled;

    float    trip_start_fuel;
    uint32_t trip_start_odo;
    float    cycle_start_fuel;
    uint32_t cycle_start_odo;

    #define MAX_DRIVE_CYCLES 15
    DriveCycle drive_cycles[MAX_DRIVE_CYCLES];
    uint8_t drive_cycle_count;
    uint32_t drive_cycle_last_save_time;

    uint8_t  engine_cycle_max_speed;
    uint8_t  engine_cycle_avg_speed;
    uint16_t engine_cycle_avg_consumption_x10;
    uint32_t engine_cycle_distance_m;
    uint32_t engine_cycle_moving_sec;
    float    engine_cycle_fuel_used;
    bool     engine_cycle_valid;

    uint32_t dayOdometerMeters;
    bool     dayOdometerDirty;

    uint16_t engine_last_rpm;
        /* ================ ИНТЕРНЕТ-РЕЖИМ ================ */
    bool internet_mode_active;    // true, когда подключены к интернету
    bool ftp_server_active;
        /* ---------- Климат-контроль (телеметрия модуля 0x02) ---------- */
    float   climate_cabin_temp;      // Температура в салоне, °C
    float   climate_humidity;        // Влажность, %
    float   climate_ntc_driver_feet; // Температура у ног водителя, °C
    float   climate_ntc_outlet;      // Температура выходного потока, °C
    float   climate_ntc_outside;     // Уличная температура, °C
    uint8_t climate_flow_angle;      // Текущий угол заслонки потока (0–180)
    uint8_t climate_temp_angle;      // Текущий угол заслонки температуры (0–180)
    uint8_t climate_auto_mode;       // 1 – авто, 0 – ручной
    uint8_t climate_preset;          // 0 – нет, 1 – Комфорт, 2 – Разморозка, 3 – Вентиляция
    uint8_t climate_inlet_relay;     // 0 – забор улица, 1 – подкапот
    bool    climate_data_updated;    // Флаг обновления (необязательно, можно проверять dirty)

} CarData;

uint32_t CarData_getFuelColor(const CarData* data);
uint32_t CarData_getBatteryColor(const CarData* data);
uint32_t CarData_getTempColor(const CarData* data);
uint32_t CarData_getSpeedColor(const CarData* data);
uint32_t CarData_getRPMColor(const CarData* data);
uint32_t CarData_getLPHColor(const CarData* data);

void CarData_formatTimeHMS(uint32_t totalSeconds, char* buffer, size_t bufferSize);

bool CarData_Init(void);
CarData* CarData_Get(void);
bool CarData_Lock(uint32_t timeout_ms);
void CarData_Unlock(void);

void CarData_set_time_synced(bool synced);

size_t CarData_get_size(void);

#ifdef __cplusplus
}
#endif

#endif /* CAR_DATA_H */