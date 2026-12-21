package com.hotel.packcheck.architecture;

import com.tngtech.archunit.core.domain.Dependency;
import com.tngtech.archunit.core.domain.JavaClass;
import com.tngtech.archunit.core.domain.JavaClasses;
import com.tngtech.archunit.core.importer.ClassFileImporter;
import com.tngtech.archunit.core.importer.ImportOption;
import org.junit.jupiter.api.BeforeAll;
import org.junit.jupiter.api.Test;

import java.util.Set;
import java.util.TreeSet;

import static com.tngtech.archunit.lang.syntax.ArchRuleDefinition.noClasses;
import static org.junit.jupiter.api.Assertions.assertEquals;

/**
 * Enforces the modular-monolith boundaries (see claude/backend-cleanup-plan.md).
 *
 * <p>Modules are the first package below {@code com.hotel.packcheck}
 * (auth, account, hotel, cart, floor, dispatch, telemetry, health, common).
 * A module's repositories may only be used inside that module; other modules
 * go through its services.
 */
class ModuleBoundaryTest {

    private static final String ROOT = "com.hotel.packcheck";

    /**
     * Cross-module repository uses that exist today and are removed by a later
     * phase. Each entry is "originClass -> repositoryClass". The test also fails
     * when an entry is no longer needed, so this list only ever shrinks.
     */
    private static final Set<String> TEMPORARY_EXCEPTIONS = Set.of(
            // Phase 2 (hotel isolation / floor): go through FloorService and an account service
            "hotel.service.HotelConfigurationService -> account.domain.AdminRepository",
            "hotel.service.HotelConfigurationService -> floor.domain.FloorRepository",
            // Phase 3 (MQTT): cart lookups through CartService
            "telemetry.mqtt.MqttService -> cart.domain.CartRepository",
            // Phase 4 (dispatch): cart lookups through CartService
            "dispatch.service.TaskService -> cart.domain.CartRepository",
            // Phase 5 (security): auth and account use account/hotel services
            "account.service.BellboyHeadService -> hotel.domain.HotelRepository",
            "auth.security.AdminUserDetailsService -> account.domain.AdminRepository",
            "auth.security.BellboyHeadUserDetailsService -> account.domain.BellboyHeadRepository",
            "auth.security.GoogleOAuth2SuccessHandler -> account.domain.AdminRepository",
            "auth.service.AdminAuthenticationService -> account.domain.AdminRepository",
            "auth.service.BellboyHeadAuthenticationService -> account.domain.BellboyHeadRepository"
    );

    private static JavaClasses classes;

    @BeforeAll
    static void importClasses() {
        classes = new ClassFileImporter()
                .withImportOption(ImportOption.Predefined.DO_NOT_INCLUDE_TESTS)
                .importPackages(ROOT);
    }

    @Test
    void controllersDoNotUseRepositories() {
        noClasses()
                .that().resideInAPackage(ROOT + "..controller..")
                .should().dependOnClassesThat().haveSimpleNameEndingWith("Repository")
                .check(classes);
    }

    @Test
    void repositoriesAreOnlyUsedInsideTheirOwnModule() {
        Set<String> found = new TreeSet<>();

        for (JavaClass origin : classes) {
            for (Dependency dependency : origin.getDirectDependenciesFromSelf()) {
                JavaClass target = dependency.getTargetClass();
                if (!target.getPackageName().startsWith(ROOT + ".")
                        || !target.getSimpleName().endsWith("Repository")) {
                    continue;
                }
                String originModule = module(origin);
                String targetModule = module(target);
                if (!originModule.equals(targetModule)) {
                    found.add(relative(outermost(origin)) + " -> " + relative(target));
                }
            }
        }

        assertEquals(
                new TreeSet<>(TEMPORARY_EXCEPTIONS),
                found,
                "Cross-module repository use changed. New ones must go through the "
                        + "owning module's service; removed ones must be deleted from "
                        + "TEMPORARY_EXCEPTIONS.");
    }

    private static JavaClass outermost(JavaClass javaClass) {
        JavaClass current = javaClass;
        while (current.getEnclosingClass().isPresent()) {
            current = current.getEnclosingClass().get();
        }
        return current;
    }

    private static String module(JavaClass javaClass) {
        String relative = javaClass.getPackageName().substring(ROOT.length());
        if (relative.isEmpty()) {
            return "";
        }
        String withoutDot = relative.substring(1);
        int dot = withoutDot.indexOf('.');
        return dot < 0 ? withoutDot : withoutDot.substring(0, dot);
    }

    private static String relative(JavaClass javaClass) {
        return javaClass.getName().substring(ROOT.length() + 1);
    }
}
