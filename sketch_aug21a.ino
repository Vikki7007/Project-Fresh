#include <Wire.h>
#include <SparkFun_AS7265X.h>

AS7265X sensor;

// Calibration constants - ADJUSTED for low-signal conditions
const float NIR_FRESH_MIN = 15.0;     // Lowered from 120 - Minimum NIR for fresh fruit
const float NIR_STALE_MAX = 5.0;      // Lowered from 60 - Maximum NIR for stale fruit
const float RATIO_FRESH_MIN = 0.8;    // Lowered from 1.3 - Minimum G/R ratio for fresh fruit
const float RATIO_STALE_MAX = 0.3;    // Lowered from 0.8 - Maximum G/R ratio for stale fruit
const float YELLOW_FRESH_MIN = 40.0;  // Lowered from 80 - Minimum yellow for fresh fruit

// Structure to hold analysis results
struct FreshnessResult {
  int score;
  int probability;
  String category; // "FRESH", "AVERAGE", "STALE"
  int confidence;
  float color_ratio;
  int nir_contribution;
  int ratio_contribution;
  int yellow_contribution;
  int quality_contribution;
  float total_signal;
};

void setup() {
  Serial.begin(9600);
  Wire.begin();
  
  if (!sensor.begin()) {
    Serial.println(F("Sensor not found!"));
    while (1);
  }
  
  // Optimized settings for consistent readings
  sensor.setIntegrationCycles(60);     // Increased for better accuracy
  sensor.setGain(AS7265X_GAIN_16X);    // Balanced gain
  sensor.enableBulb(AS7265x_LED_WHITE);
  sensor.setBulbCurrent(AS7265x_LED_WHITE, AS7265X_LED_CURRENT_LIMIT_25MA);
  
  Serial.println(F("Enhanced Fruit Freshness Analyzer"));
  Serial.println(F("Optimal distance: 3-5cm from fruit"));
  Serial.println(F("Warming up sensors..."));
  delay(3000);
  Serial.println(F("Ready for analysis!"));
}

void loop() {
  // Take multiple readings for better accuracy
  float green_sum = 0, red_sum = 0, nir_sum = 0, yellow_sum = 0;
  int valid_readings = 0;
  
  // Take 3 readings and average them
  for (int i = 0; i < 3; i++) {
    sensor.takeMeasurements();
    
    float g = sensor.getCalibratedD();  // Green
    float r = sensor.getCalibratedH();  // Red  
    float n = sensor.getCalibratedK();  // NIR
    float y = sensor.getCalibratedE();  // Yellow
    
    // Only use valid readings (not saturated)
    if (g < 2000 && r < 2000 && n < 2000 && y < 2000) {
      green_sum += g;
      red_sum += r;
      nir_sum += n;
      yellow_sum += y;
      valid_readings++;
    }
    
    delay(200);
  }
  
  // Check if we have enough valid readings
  if (valid_readings < 2) {
    Serial.println(F("MEASUREMENT ERROR - Adjust position"));
    delay(2000);
    return;
  }
  
  // Calculate averages
  float green = green_sum / valid_readings;
  float red = red_sum / valid_readings;
  float nir = nir_sum / valid_readings;
  float yellow = yellow_sum / valid_readings;
  
  // Debug: Print raw sensor values for calibration
  Serial.print(F("RAW VALUES - G:"));
  Serial.print(green, 1);
  Serial.print(F(" R:"));
  Serial.print(red, 1);
  Serial.print(F(" N:"));
  Serial.print(nir, 1);
  Serial.print(F(" Y:"));
  Serial.println(yellow, 1);
  
  // Validate measurement conditions
  int validation_result = validateMeasurement(green, red, nir, yellow);
  if (validation_result != 0) {
    printValidationError(validation_result, green + red + nir + yellow);
    delay(2000);
    return;
  }
  
  // Calculate enhanced freshness score and probability
  FreshnessResult result = analyzeFreshness(green, red, nir, yellow);
  
  // Output results in structured format
  Serial.print(F("FRESHNESS_SCORE:"));
  Serial.println(result.score);
  Serial.print(F("PROBABILITY:"));
  Serial.print(result.probability);
  Serial.println(F("%"));
  Serial.print(F("CATEGORY:"));
  Serial.println(result.category);
  Serial.print(F("CONFIDENCE:"));
  Serial.print(result.confidence);
  Serial.println(F("%"));
  
  // Detailed breakdown
  Serial.println(F("--- Analysis Details ---"));
  Serial.print(F("NIR Structure: ")); Serial.print(nir, 1);
  Serial.print(F(" -> ")); Serial.print(result.nir_contribution); Serial.println(F("pts"));
  
  Serial.print(F("Color Ratio: ")); Serial.print(result.color_ratio, 2);
  Serial.print(F(" -> ")); Serial.print(result.ratio_contribution); Serial.println(F("pts"));
  
  Serial.print(F("Yellow Content: ")); Serial.print(yellow, 1);
  Serial.print(F(" -> ")); Serial.print(result.yellow_contribution); Serial.println(F("pts"));
  
  Serial.print(F("Signal Quality: ")); Serial.print(result.total_signal, 0);
  Serial.print(F(" -> ")); Serial.print(result.quality_contribution); Serial.println(F("pts"));
  
  // Print category name and recommendation
  printCategoryAndRecommendation(result.category);
  
  Serial.println(F("========================"));
  delay(3000);
}

int validateMeasurement(float g, float r, float n, float y) {
  float total = g + r + n + y;
  
  // Check for oversaturation
  if (total > 2500 || n > 1200 || g > 800 || r > 800) {
    return 1; // TOO_CLOSE
  }
  
  // Check for insufficient signal
  if (total < 30) {
    return 2; // NO_FRUIT
  }
  
  // Check for ambient light only
  if (n < 10 && total < 100) {
    return 3; // AMBIENT_ONLY
  }
  
  // Check for uneven lighting
  if (n > 500 && (g < 20 || r < 20)) {
    return 4; // UNEVEN_LIGHTING
  }
  
  return 0; // OK
}

void printValidationError(int error_code, float total_signal) {
  switch (error_code) {
    case 1:
      Serial.print(F("TOO CLOSE - Move back 1-2cm (Signal: "));
      Serial.print(total_signal, 0);
      Serial.println(F(")"));
      break;
    case 2:
      Serial.print(F("NO FRUIT DETECTED - Place closer (Signal: "));
      Serial.print(total_signal, 0);
      Serial.println(F(")"));
      break;
    case 3:
      Serial.println(F("AMBIENT LIGHT ONLY - Position fruit properly"));
      break;
    case 4:
      Serial.println(F("UNEVEN LIGHTING - Adjust fruit angle"));
      break;
  }
}

void printCategoryAndRecommendation(String category) {
  Serial.print(F("Category: "));
  Serial.println(category);
  
  if (category == "FRESH") {
    Serial.println(F("Recommendation: Excellent quality, safe to consume!"));
  } else if (category == "AVERAGE") {
    Serial.println(F("Recommendation: Decent quality, consume soon."));
  } else { // STALE
    Serial.println(F("Recommendation: Poor quality, avoid consumption."));
  }
}

FreshnessResult analyzeFreshness(float g, float r, float n, float y) {
  FreshnessResult result;
  result.total_signal = g + r + n + y;
  
  // Improved color ratio calculation with better handling of low values
  if (r > 0.5) {
    result.color_ratio = g / r;
  } else if (g > 0.5) {
    result.color_ratio = g; // If red is negligible, use green value directly
  } else {
    result.color_ratio = 0;
  }
  
  // Enhanced NIR Analysis (0-40 points) - Adjusted for lower signal levels
  if (n >= 25) {
    result.nir_contribution = 35 + min(5, (int)((n - 25) / 5));
  } else if (n >= NIR_FRESH_MIN) {
    result.nir_contribution = 25 + (int)((n - NIR_FRESH_MIN) * 1.0); // 25-35 points
  } else if (n >= 10) {
    result.nir_contribution = 15 + (int)((n - 10) * 2.0); // 15-25 points
  } else if (n >= NIR_STALE_MAX) {
    result.nir_contribution = 8 + (int)((n - NIR_STALE_MAX) * 1.4); // 8-15 points
  } else if (n >= 2) {
    result.nir_contribution = 4 + (int)(n * 1.3); // 4-8 points
  } else {
    result.nir_contribution = 1;
  }
  
  // Enhanced Color Analysis (0-35 points) - More weight since NIR is low
  float color_total = g + r;
  int color_points = 0;
  
  // Color ratio component (0-20 points)
  if (result.color_ratio >= 2.0) {
    color_points += 20;
  } else if (result.color_ratio >= 1.5) {
    color_points += 16;
  } else if (result.color_ratio >= 1.0) {
    color_points += 12;
  } else if (result.color_ratio >= 0.7) {
    color_points += 8;
  } else if (result.color_ratio >= 0.4) {
    color_points += 4;
  } else {
    color_points += 1;
  }
  
  // Color intensity component (0-15 points)
  if (color_total >= 50) {
    color_points += 15;
  } else if (color_total >= 30) {
    color_points += 12;
  } else if (color_total >= 15) {
    color_points += 8;
  } else if (color_total >= 5) {
    color_points += 4;
  } else {
    color_points += 1;
  }
  
  result.ratio_contribution = color_points;
  
  // Enhanced Yellow Content Analysis (0-20 points)
  if (y >= 80) {
    result.yellow_contribution = 18 + min(2, (int)((y - 80) / 20));
  } else if (y >= 60) {
    result.yellow_contribution = 15;
  } else if (y >= YELLOW_FRESH_MIN) {
    result.yellow_contribution = 12;
  } else if (y >= 25) {
    result.yellow_contribution = 8;
  } else if (y >= 10) {
    result.yellow_contribution = 5;
  } else {
    result.yellow_contribution = 2;
  }
  
  // Signal Quality Analysis (0-5 points) - Reduced weight
  if (result.total_signal >= 200) {
    result.quality_contribution = 5;
  } else if (result.total_signal >= 100) {
    result.quality_contribution = 4;
  } else if (result.total_signal >= 50) {
    result.quality_contribution = 3;
  } else if (result.total_signal >= 20) {
    result.quality_contribution = 2;
  } else {
    result.quality_contribution = 1;
  }
  
  // Calculate total score
  result.score = result.nir_contribution + result.ratio_contribution + 
                result.yellow_contribution + result.quality_contribution;
  
  // Ensure score is within bounds
  result.score = constrain(result.score, 0, 100);
  
  // Enhanced probability calculation based on your scoring system
  if (result.score >= 45) {
    result.probability = 70 + (result.score - 45) * 0.55; // 70-100% for FRESH
  } else if (result.score >= 38) {
    result.probability = 45 + (result.score - 38) * 3.57; // 45-70% for AVERAGE  
  } else if (result.score >= 25) {
    result.probability = 20 + (result.score - 25) * 1.92; // 20-45% for upper STALE
  } else if (result.score >= 15) {
    result.probability = 10 + (result.score - 15) * 1.0; // 10-20% for mid STALE
  } else {
    result.probability = result.score * 0.67; // 0-10% for lower STALE
  }
  
  // Your exact category requirements
  if (result.score >= 45) {
    result.category = "FRESH"; // 45+ = FRESH (70-100% probability)
  } else if (result.score >= 38) {
    result.category = "AVERAGE"; // 38-44 = AVERAGE (45-70% probability)
  } else {
    result.category = "STALE"; // <38 = STALE (0-45% probability)
  }
  
  // Confidence calculation considering signal variability
  if (result.total_signal >= 150 && (g > 5 || r > 5)) {
    result.confidence = 80 + min(20, (int)(result.total_signal / 20));
  } else if (result.total_signal >= 80) {
    result.confidence = 60 + (int)(result.total_signal / 10);
  } else if (result.total_signal >= 40) {
    result.confidence = 45;
  } else {
    result.confidence = 30;
  }
  
  result.confidence = constrain(result.confidence, 30, 100);
  
  return result;
}
