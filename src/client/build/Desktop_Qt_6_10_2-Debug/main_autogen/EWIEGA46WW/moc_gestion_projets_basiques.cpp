/****************************************************************************
** Meta object code from reading C++ file 'gestion_projets_basiques.hpp'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.10.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../gestion_projets_basiques.hpp"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'gestion_projets_basiques.hpp' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.10.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN17ProjectRepositoryE_t {};
} // unnamed namespace

template <> constexpr inline auto ProjectRepository::qt_create_metaobjectdata<qt_meta_tag_ZN17ProjectRepositoryE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "ProjectRepository",
        "networkError",
        "",
        "message",
        "projectCreated",
        "ProjectId",
        "id",
        "projectListReceived",
        "std::vector<ProjectMetaData>",
        "list",
        "projectDeleted",
        "success",
        "projectOpened"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'networkError'
        QtMocHelpers::SignalData<void(const QString &)>(1, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 3 },
        }}),
        // Signal 'projectCreated'
        QtMocHelpers::SignalData<void(ProjectId)>(4, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 5, 6 },
        }}),
        // Signal 'projectListReceived'
        QtMocHelpers::SignalData<void(const std::vector<ProjectMetaData> &)>(7, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 8, 9 },
        }}),
        // Signal 'projectDeleted'
        QtMocHelpers::SignalData<void(bool)>(10, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::Bool, 11 },
        }}),
        // Signal 'projectOpened'
        QtMocHelpers::SignalData<void(ProjectId)>(12, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 5, 6 },
        }}),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<ProjectRepository, qt_meta_tag_ZN17ProjectRepositoryE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject ProjectRepository::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17ProjectRepositoryE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17ProjectRepositoryE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN17ProjectRepositoryE_t>.metaTypes,
    nullptr
} };

void ProjectRepository::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ProjectRepository *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->networkError((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 1: _t->projectCreated((*reinterpret_cast<std::add_pointer_t<ProjectId>>(_a[1]))); break;
        case 2: _t->projectListReceived((*reinterpret_cast<std::add_pointer_t<std::vector<ProjectMetaData>>>(_a[1]))); break;
        case 3: _t->projectDeleted((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1]))); break;
        case 4: _t->projectOpened((*reinterpret_cast<std::add_pointer_t<ProjectId>>(_a[1]))); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (ProjectRepository::*)(const QString & )>(_a, &ProjectRepository::networkError, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (ProjectRepository::*)(ProjectId )>(_a, &ProjectRepository::projectCreated, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (ProjectRepository::*)(const std::vector<ProjectMetaData> & )>(_a, &ProjectRepository::projectListReceived, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (ProjectRepository::*)(bool )>(_a, &ProjectRepository::projectDeleted, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (ProjectRepository::*)(ProjectId )>(_a, &ProjectRepository::projectOpened, 4))
            return;
    }
}

const QMetaObject *ProjectRepository::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ProjectRepository::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17ProjectRepositoryE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int ProjectRepository::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 5)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 5;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 5)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 5;
    }
    return _id;
}

// SIGNAL 0
void ProjectRepository::networkError(const QString & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1);
}

// SIGNAL 1
void ProjectRepository::projectCreated(ProjectId _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}

// SIGNAL 2
void ProjectRepository::projectListReceived(const std::vector<ProjectMetaData> & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 2, nullptr, _t1);
}

// SIGNAL 3
void ProjectRepository::projectDeleted(bool _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 3, nullptr, _t1);
}

// SIGNAL 4
void ProjectRepository::projectOpened(ProjectId _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 4, nullptr, _t1);
}
QT_WARNING_POP
