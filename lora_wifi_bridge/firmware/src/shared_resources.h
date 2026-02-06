/**
 * @file shared_resources.h
 * @brief Shared resources between FreeRTOS tasks
 *
 * Contains extern declarations for global instances and mutexes
 * that are shared between multiple vtasks.
 *
 * All resources are created in main.cpp.
 */

#ifndef SHARED_RESOURCES_H
#define SHARED_RESOURCES_H

#include "FreeRTOS.h"
#include "semphr.h"

// Forward declarations (drivers - no FreeRTOS dependency)
class CI2C;
class CSPI;
class CEeprom;
class CATECC608;

//==============================================================================
// Mutexes
//==============================================================================

/**
 * @brief Mutex for I2C bus access
 * Protects concurrent access to I2C bus (EEPROM + ATECC608)
 * Must be taken before any I2C operation in vtasks
 */
extern SemaphoreHandle_t g_mutexI2c;

//==============================================================================
// Hardware Instances
//==============================================================================

/**
 * @brief I2C0 instance (EEPROM)
 */
extern CI2C* g_pI2c;

/**
 * @brief I2C1 instance (ATECC608)
 */
extern CI2C* g_pI2cAtecc;

/**
 * @brief Shared SPI instance
 */
extern CSPI* g_pSpi;

//==============================================================================
// Device Instances
//==============================================================================

/**
 * @brief EEPROM instance (on I2C bus)
 */
extern CEeprom* g_pEeprom;

/**
 * @brief ATECC608 Secure Element instance (on I2C1)
 */
extern CATECC608* g_pAtecc;

#endif // SHARED_RESOURCES_H
