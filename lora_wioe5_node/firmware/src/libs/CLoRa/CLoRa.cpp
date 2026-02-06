/**
 * @file    CLoRa.cpp
 * @brief   LoRa singleton wrapper implementation
 */

#include "CLoRa.hpp"

CLoRa& CLoRa::getInstance()
{
    static CLoRa instance;
    return instance;
}

bool CLoRa::init()
{
    if (m_initialized) {
        return true;
    }

    if (Radio_Init() != HAL_OK) {
        return false;
    }

    m_initialized = true;
    return true;
}

bool CLoRa::deinit()
{
    if (!m_initialized) {
        return true;
    }

    if (Radio_DeInit() != HAL_OK) {
        return false;
    }

    m_initialized = false;
    return true;
}

bool CLoRa::setConfig(const RadioConfig_t& config)
{
    if (!m_initialized) {
        return false;
    }

    RadioConfig_t cfg = config;  /* Copy for non-const API */
    if (Radio_SetConfig(&cfg) != HAL_OK) {
        return false;
    }

    m_config = config;
    return true;
}

bool CLoRa::setFrequency(uint32_t frequencyHz)
{
    if (!m_initialized) {
        return false;
    }

    if (Radio_SetFrequency(frequencyHz) != HAL_OK) {
        return false;
    }

    m_config.frequency = frequencyHz;
    return true;
}

bool CLoRa::setTxPower(int8_t powerDbm)
{
    if (!m_initialized) {
        return false;
    }

    if (Radio_SetTxPower(powerDbm) != HAL_OK) {
        return false;
    }

    m_config.txPower = powerDbm;
    return true;
}

bool CLoRa::setSyncWord(uint16_t syncWord)
{
    if (!m_initialized) {
        return false;
    }

    if (Radio_SetSyncWord(syncWord) != HAL_OK) {
        return false;
    }

    m_config.syncWord = syncWord;
    return true;
}

bool CLoRa::send(const uint8_t* data, uint8_t len, uint32_t timeoutMs)
{
    if (!m_initialized || data == nullptr || len == 0) {
        return false;
    }

    /* Cast away const - underlying API doesn't modify data */
    return Radio_Send(const_cast<uint8_t*>(data), len, timeoutMs) == HAL_OK;
}

bool CLoRa::receive(uint8_t* data, uint8_t& len, uint32_t timeoutMs)
{
    if (!m_initialized || data == nullptr) {
        return false;
    }

    len = 0;
    HAL_StatusTypeDef status = Radio_Receive(data, &len, timeoutMs);

    return (status == HAL_OK && len > 0);
}

bool CLoRa::startRx(uint32_t timeoutMs)
{
    if (!m_initialized) {
        return false;
    }

    return Radio_StartRx(timeoutMs) == HAL_OK;
}

void CLoRa::processIrq()
{
    Radio_ProcessIRQ();
}

bool CLoRa::getRxData(uint8_t* data, uint8_t& len)
{
    if (!m_initialized || data == nullptr) {
        len = 0;
        return false;
    }

    return Radio_GetRxData(data, &len) == HAL_OK;
}

bool CLoRa::sleep()
{
    if (!m_initialized) {
        return false;
    }

    return Radio_SetSleep() == HAL_OK;
}

bool CLoRa::standby()
{
    if (!m_initialized) {
        return false;
    }

    return Radio_SetStandby() == HAL_OK;
}

RadioStatus_t CLoRa::getStatus() const
{
    return Radio_GetStatus();
}

int16_t CLoRa::getRssi() const
{
    return Radio_GetRssi();
}

int8_t CLoRa::getSnr() const
{
    return Radio_GetSnr();
}
