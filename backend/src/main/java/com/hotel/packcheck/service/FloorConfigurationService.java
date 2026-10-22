package com.hotel.packcheck.service;

import com.hotel.packcheck.entity.Floor;
import com.hotel.packcheck.repository.FloorRepository;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import com.hotel.packcheck.dto.BssidReading;

import java.util.ArrayList;
import java.util.List;
@Service
public class FloorConfigurationService {

    private final FloorRepository floorRepository;

    public FloorConfigurationService(FloorRepository floorRepository) {
        this.floorRepository = floorRepository;
    }

//    @Transactional
//    public Floor configureBssid(
//            Long floorId,
//            String bssid1,
//            String bssid2) {
//
//        Floor floor = floorRepository.findById(floorId)
//                .orElseThrow(() ->
//                        new IllegalArgumentException(
//                                "Floor not found."
//                        ));
//
//        floor.setBssid1(bssid1);
//        floor.setBssid2(bssid2);
//
//        return floorRepository.save(floor);
//    }
    @Transactional
    public Floor configureBssid(
            Long floorId,
            String bssid1,
            String bssid2,
            String bssid3,
            String bssid4,
            String bssid5,
            String bssid6,
            String bssid7,
            String bssid8,
            String bssid9,
            String bssid10,
            String bssid11,
            String bssid12,
            String bssid13,
            String bssid14,
            String bssid15,
            String bssid16,
            String bssid17,
            String bssid18,
            String bssid19,
            String bssid20) {

        Floor floor = floorRepository.findById(floorId)
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Floor not found."
                        ));

        floor.setBssid1(bssid1);
        floor.setBssid2(bssid2);
        floor.setBssid3(bssid3);
        floor.setBssid4(bssid4);
        floor.setBssid5(bssid5);
        floor.setBssid6(bssid6);
        floor.setBssid7(bssid7);
        floor.setBssid8(bssid8);
        floor.setBssid9(bssid9);
        floor.setBssid10(bssid10);
        floor.setBssid11(bssid11);
        floor.setBssid12(bssid12);
        floor.setBssid13(bssid13);
        floor.setBssid14(bssid14);
        floor.setBssid15(bssid15);
        floor.setBssid16(bssid16);
        floor.setBssid17(bssid17);
        floor.setBssid18(bssid18);
        floor.setBssid19(bssid19);
        floor.setBssid20(bssid20);

        return floorRepository.save(floor);
    }
//    @Transactional
//    public Floor configureBssid(
//            Long floorId,
//            String bssid1,
//            String bssid2,
//            String bssid3,
//            String bssid4,
//            String bssid5,
//            String bssid6,
//            String bssid7) {
//
//        Floor floor = floorRepository.findById(floorId)
//                .orElseThrow(() ->
//                        new IllegalArgumentException(
//                                "Floor not found."
//                        ));
//
//        floor.setBssid1(bssid1);
//        floor.setBssid2(bssid2);
//        floor.setBssid3(bssid3);
//        floor.setBssid4(bssid4);
//        floor.setBssid5(bssid5);
//        floor.setBssid6(bssid6);
//        floor.setBssid7(bssid7);
//
//        return floorRepository.save(floor);
//    }
//    @Transactional(readOnly = true)
//    public Integer getFloorForBssid(
//            Long hotelId,
//            String bssid) {
//
//        return floorRepository
//                .findByHotelHotelIdAndBssid1(hotelId, bssid)
//                .or(() ->
//                        floorRepository
//                                .findByHotelHotelIdAndBssid2(
//                                        hotelId,
//                                        bssid
//                                )
//                )
//                .map(Floor::getFloorNumber)
//                .orElse(null);
//    }
//
    @Transactional(readOnly = true)
    public Integer getFloorForBssid(
            Long hotelId,
            String bssid) {

        return floorRepository
                .findByHotelHotelIdAndBssid1(hotelId, bssid)
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid2(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid3(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid4(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid5(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid6(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid7(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid8(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid9(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid10(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid11(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid12(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid13(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid14(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid15(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid16(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid17(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid18(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid19(hotelId, bssid)
                )
                .or(() ->
                        floorRepository
                                .findByHotelHotelIdAndBssid20(hotelId, bssid)
                )
                .map(Floor::getFloorNumber)
                .orElse(null);
    }

    @Transactional(readOnly = true)
    public Integer getFloorFromScannedBssids(
            Long hotelId,
            List<BssidReading> scannedBssids) {

        if (scannedBssids == null || scannedBssids.isEmpty()) {
            return null;
        }

        List<Floor> floors =
                floorRepository.findByHotelHotelId(hotelId);

        int winningFloor = -1;
        int highestMatchCount = 0;
        int strongestRssi = Integer.MIN_VALUE;

        boolean tie = false;

        for (Floor floor : floors) {

            int matchCount = 0;
            int floorStrongestRssi = Integer.MIN_VALUE;

            List<String> configuredBssids = new ArrayList<>();

            configuredBssids.add(floor.getBssid1());
            configuredBssids.add(floor.getBssid2());
            configuredBssids.add(floor.getBssid3());
            configuredBssids.add(floor.getBssid4());
            configuredBssids.add(floor.getBssid5());
            configuredBssids.add(floor.getBssid6());
            configuredBssids.add(floor.getBssid7());
            configuredBssids.add(floor.getBssid8());
            configuredBssids.add(floor.getBssid9());
            configuredBssids.add(floor.getBssid10());
            configuredBssids.add(floor.getBssid11());
            configuredBssids.add(floor.getBssid12());
            configuredBssids.add(floor.getBssid13());
            configuredBssids.add(floor.getBssid14());
            configuredBssids.add(floor.getBssid15());
            configuredBssids.add(floor.getBssid16());
            configuredBssids.add(floor.getBssid17());
            configuredBssids.add(floor.getBssid18());
            configuredBssids.add(floor.getBssid19());
            configuredBssids.add(floor.getBssid20());

            for (BssidReading scanned : scannedBssids) {

                if (scanned == null || scanned.getMac() == null) {
                    continue;
                }

                String scannedMac =
                        scanned.getMac().trim().toUpperCase();

                for (String configured : configuredBssids) {

                    if (configured == null) {
                        continue;
                    }

                    if (scannedMac.equals(
                            configured.trim().toUpperCase())) {

                        matchCount++;

                        if (scanned.getRssi() > floorStrongestRssi) {
                            floorStrongestRssi = scanned.getRssi();
                        }

                        break;
                    }
                }
            }

            if (matchCount > highestMatchCount) {

                highestMatchCount = matchCount;
                winningFloor = floor.getFloorNumber();
                strongestRssi = floorStrongestRssi;
                tie = false;

            } else if (
                    matchCount > 0 &&
                            matchCount == highestMatchCount) {

                tie = true;
            }
        }

        if (highestMatchCount == 0 || tie) {
            return null;
        }

        return winningFloor;
    }
}