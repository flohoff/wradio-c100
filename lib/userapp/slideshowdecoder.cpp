/*
 * Copyright (C) 2018 IRT GmbH
 *
 * Author:
 *  Fabian Sattler
 *
 * This file is a part of IRT DAB library.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 */

#include "common/logging.h"
#include "userapp/slideshowdecoder.h"

#include <iostream>

#include "common/datatypes.h"

SlideshowDecoder::SlideshowDecoder() {

}

SlideshowDecoder::~SlideshowDecoder() {

}

registeredtables::USERAPPLICATIONTYPE SlideshowDecoder::getUserApplicationType() const {
    return registeredtables::USERAPPLICATIONTYPE::MOT_SLIDESHOW;
}

void SlideshowDecoder::applicationDataInput(const std::vector<uint8_t> &appData, uint8_t dataType) {

}

void SlideshowDecoder::motApplicationDataInput(const MOT_Data& motData) {
    //std::cout << m_logTag << " ### Slideshow data input: " << +motData.motBodySize << " : " << +motData.motBodyData.size() << std::endl;

    auto slidePtr = std::make_shared<DabSlideshow>();

    for(const auto& param : motData.motHeaderParams) {
        WLOG_DEBUG("userapp", "Slideshow Header ParamID: " << std::hex << +param.first << std::dec << ", length: " << +param.second.size());
        switch(param.first) {
            case 0x04: {
                //ExpireTime
                //TODO expiretime parameters parsing and set slide param
                bool validityFlag = (param.second[0] & 0x80) >> 7 != 0;
                WLOG_DEBUG("userapp", "Slideshow Header ExpireTime: " << +validityFlag);
                break;
            }
            case 0x05: {
                //Triggertime
                //TODO triggertime parameters parsing and set slide param
                bool validityFlag = (param.second[0] & 0x80) >> 7 != 0;
                WLOG_DEBUG("userapp", "Slideshow Header TriggerTime: " << +validityFlag);
                break;
            }
            case 0x0C: {
                //Contentname
                uint8_t characterSetIndicator = static_cast<uint8_t>((param.second[0] & 0xF0) >> 4);
                slidePtr->contentName.insert(slidePtr->contentName.begin(), param.second.begin() + 1, param.second.end());
                WLOG_DEBUG("userapp", "Slideshow Header ContentName: " << slidePtr->contentName << " CharacterSet: " << +characterSetIndicator);
                break;
            }
            case 0x25: {
                //CategoryId/SlideId
                slidePtr->categoryId = static_cast<uint8_t>(param.second[0] & 0xFF);
                slidePtr->slideId = static_cast<uint8_t>(param.second[1] & 0xFF);
                slidePtr->isCategorized = true;
                WLOG_DEBUG("userapp", "Slideshow Header CategoryID: " << +slidePtr->categoryId << ", SLideID: " << +slidePtr->slideId);
                break;
            }
            case 0x26: {
                //CategoryTitle
                slidePtr->categoryTitle.insert(slidePtr->categoryTitle.begin(), param.second.begin(), param.second.end());
                WLOG_DEBUG("userapp", "Slideshow Header CategoryTitle: " << slidePtr->categoryTitle);
                break;
            }
            case 0x27: {
                //ClickThroughURL
                slidePtr->clickThroughUrl.insert(slidePtr->clickThroughUrl.begin(), param.second.begin(), param.second.end());
                WLOG_DEBUG("userapp", "Slideshow Header ClickThroughURL: " << slidePtr->clickThroughUrl);
                break;
            }
            case 0x28: {
                //AlternativeLocationURL
                slidePtr->alternativeLocationUrl.insert(slidePtr->alternativeLocationUrl.begin(), param.second.begin(), param.second.end());
                WLOG_DEBUG("userapp", "Slideshow Header AlternativeLocationURL: " << slidePtr->alternativeLocationUrl);
                break;
            }
            case 0x29: {
                //Alert
                break;
            }
            default: {
                break;
            }
        }
    }

    slidePtr->slideshowData = motData.motBodyData;
    slidePtr->contentSubType = motData.motContentSubtype;
    slidePtr->mimeType = IMAGE_MIMETYPE[motData.motContentSubtype];
    WLOG_DEBUG("userapp", "Slideshow Header Subtype: " << +slidePtr->contentSubType << " MIMEType: " << slidePtr->mimeType);

    m_userappDataDispatcher.invoke(slidePtr);
}

std::shared_ptr<DabUserapplicationDecoder::UserapplicationDataCallback> SlideshowDecoder::registerUserapplicationDataCallback(DabUserapplicationDecoder::UserapplicationDataCallback appSpecificDataCallback) {
    return m_userappDataDispatcher.add(appSpecificDataCallback);
}

void SlideshowDecoder::reset() {

}

