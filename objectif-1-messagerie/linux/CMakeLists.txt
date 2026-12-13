cmake_minimum_required(VERSION 3.16)

project(NGoma VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickControls2)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(appNGoma
    src/main.cpp
)

# Singletons QML : Theme (charte rouge) et MockBridge (mock du pont UI <-> TModeler)
set_source_files_properties(qml/Theme.qml qml/MockBridge.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(appNGoma
    URI ai.tambo.foundation.ngoma
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/MockBridge.qml
        qml/SplashScreen.qml
        qml/AuthScreen.qml
        qml/HomeScreen.qml
        qml/ConversationView.qml
        qml/Avatar.qml
        qml/AppShell.qml
        qml/VideosScreen.qml
        qml/PeopleScreen.qml
        qml/ProfileScreen.qml
        qml/PostMiniature.qml
        qml/CommentLine.qml
    SOURCES
        src/models.h
        src/models.cpp
        src/viewmodels.hpp
        src/passwords.h
        src/passwords.cpp
        src/userrepository.h
        src/userrepository.cpp
        src/accountbridge.h
        src/accountbridge.cpp
)

# TModeler C++ via FetchContent (même schéma que cpp/tests/qtcreator)
include(FetchContent)

FetchContent_Declare(
    TModeler
    GIT_REPOSITORY https://github.com/TTT-GH/TModeler.git
    GIT_TAG main
    SOURCE_SUBDIR cpp
)
FetchContent_MakeAvailable(TModeler)

# --- Correctif TModeler (main) -------------------------------------------
# La bibliothèque Linux précompilée a été générée avec un membre
# `tableFields` dans TFilterBuilder, absent de l'en-tête publié. Sans ce
# membre, la classe a une taille de 40 octets au lieu de 64 et toute requête
# écrase la mémoire (crash au premier accès aux modèles).
set(NGOMA_TMODELER_FILTERBUILDER "${TModeler_SOURCE_DIR}/include/ms/TFilterBuilder.h")
if(EXISTS "${NGOMA_TMODELER_FILTERBUILDER}")
    file(READ "${NGOMA_TMODELER_FILTERBUILDER}" _ngoma_tfb)
    if(NOT _ngoma_tfb MATCHES "tableFields")
        string(REPLACE
            "#include \"core/Tob.hpp\""
            "#include \"core/Tob.hpp\"\n#include \"db/Ttable.h\""
            _ngoma_tfb "${_ngoma_tfb}")
        string(REPLACE
            "std::vector<std::vector<std::string>> fieldsKeys;"
            "std::vector<std::vector<std::string>> fieldsKeys;\n    std::vector<std::vector<TtableField>> tableFields;"
            _ngoma_tfb "${_ngoma_tfb}")
        file(WRITE "${NGOMA_TMODELER_FILTERBUILDER}" "${_ngoma_tfb}")
        message(STATUS "TModeler : TFilterBuilder aligné sur la bibliothèque précompilée")
    endif()
endif()

# La bibliothèque précompilée lit `tableFields` pendant la lecture des
# résultats, mais l'en-tête de Tms.hpp ne le remplit plus. On alimente ce
# vecteur avec les types réels des champs (TEXT, INTEGER, ...).
set(NGOMA_TMODELER_TMS "${TModeler_SOURCE_DIR}/include/ms/Tms.hpp")
if(EXISTS "${NGOMA_TMODELER_TMS}")
    file(READ "${NGOMA_TMODELER_TMS}" _ngoma_tms)
    if(NOT _ngoma_tms MATCHES "NGOMA_TABLE_FIELDS_PATCH")
        string(REPLACE
            "    builder->addSelect(clause); // on ajoute les colonnes au SELECT global\n}"
            "    builder->addSelect(clause); // on ajoute les colonnes au SELECT global\n\n    // NGOMA_TABLE_FIELDS_PATCH : la bibliothèque précompilée lit\n    // `tableFields` dans son callback de lecture et pour citer les valeurs\n    // texte du WHERE. L'en-tête publié ne le remplit plus.\n    std::map<std::string, std::string> fieldTypes;\n    for (const auto& entry : tms.modelClass()->getFields()) {\n        if (entry.second.type() == typeid(BaseField*)) {\n            const auto* field = std::any_cast<BaseField*>(entry.second);\n            switch (field->getType()) {\n            case TFtype::INTEGER: fieldTypes[entry.first] = \"INTEGER\"; break;\n            case TFtype::VARCHAR: fieldTypes[entry.first] = \"VARCHAR\"; break;\n            case TFtype::TEXT:    fieldTypes[entry.first] = \"TEXT\";    break;\n            case TFtype::REAL:    fieldTypes[entry.first] = \"REAL\";    break;\n            case TFtype::GEO:     fieldTypes[entry.first] = \"GEO\";     break;\n            case TFtype::BLOB:    fieldTypes[entry.first] = \"BLOB\";    break;\n            }\n        }\n    }\n\n    std::vector<TtableField> tableFields;\n    tableFields.reserve(fields.size());\n    for (const std::string& field : fields) {\n        auto type = fieldTypes.find(field);\n        tableFields.emplace_back(field, type != fieldTypes.end() ? type->second : std::string(\"TEXT\"));\n    }\n    builder->tableFields.push_back(std::move(tableFields));\n}"
            _ngoma_tms "${_ngoma_tms}")
        file(WRITE "${NGOMA_TMODELER_TMS}" "${_ngoma_tms}")
        message(STATUS "TModeler : Tms.hpp alimente tableFields")
    endif()
endif()

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.2
)
FetchContent_MakeAvailable(nlohmann_json)

qt_add_resources(appNGoma "icon" PREFIX "/" FILES ngoma.png)

target_include_directories(appNGoma PRIVATE src)

set_target_properties(appNGoma PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appNGoma
    PRIVATE Qt6::Quick
    PRIVATE Qt6::QuickControls2
    PRIVATE TModeler
    PRIVATE TModelerQtAdapter
    PUBLIC nlohmann_json::nlohmann_json
)

# Test de fumée du module utilisateurs (optionnel, désactivé par défaut).
option(NGOMA_BUILD_SMOKE_TEST "Construire le test du module utilisateurs" OFF)
if(NGOMA_BUILD_SMOKE_TEST)
    qt_add_executable(userSmokeTest
        src/smoke_user.cpp
        src/models.cpp
        src/passwords.cpp
        src/userrepository.cpp
        src/accountbridge.cpp
    )
    target_include_directories(userSmokeTest PRIVATE src)
    target_link_libraries(userSmokeTest
        PRIVATE Qt6::Core
        PRIVATE TModeler
        PUBLIC nlohmann_json::nlohmann_json
    )
    if(NGOMA_SMOKE_TEST_ASAN)
        target_compile_options(userSmokeTest PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
        target_link_options(userSmokeTest PRIVATE -fsanitize=address)
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS appNGoma
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
