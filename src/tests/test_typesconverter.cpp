#include <limits>

#include <QTest>
#include <QUuid>

#include <QUaServer>

class TestTypesConverter : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void utf8StringConversions_data();
    void utf8StringConversions();
    void nativeFloatingPointEncoding();
    void scalarRoundTrip_data();
    void scalarRoundTrip();
    void statusCodePreservesTypeAndValue();
    void byteArrayMapsToByteString();
    void builtInSubtypeIsReadAsBuiltInType();
    void listRoundTrip();
    void arrayCanBeReadAsVector();
    void matrixIsEncodedRowMajor();
    void matrixRoundTrip();
    void threeDimensionalArrayRoundTrip();
    void nonRectangularNestingIsNotMatrix_data();
    void nonRectangularNestingIsNotMatrix();
    void inconsistentArrayDimensionsAreReadFlat();
    void builtinStructureRoundTrip();
    void undecodedExtensionObjectIsInvalid();
    void emptyVariantIsEmpty();
    void invalidDateTimeIsNullUaDateTime();
    void extremeUaDateTimeIsInvalid_data();
    void extremeUaDateTimeIsInvalid();
    void dateTimeIsReadAsUtc();
    void arrayWithInconvertibleElementIsEmpty();
    void nodeIdStringConversions();
    void typeIndexOfBuiltinAndUnknownTypes();
    void arrayTypeHelpers();
    void localizedTextListStringRoundTrip();
};

///
/// \brief Registers the converters and container metatypes that QUaServer would otherwise register.
///
void TestTypesConverter::initTestCase()
{
    QUaTypesConverter::registerCustomTypes();
}

void TestTypesConverter::utf8StringConversions_data()
{
    QTest::addColumn<QString>("text");
    QTest::newRow("empty") << QString();
    QTest::newRow("ascii") << QStringLiteral("Plant/Line");
    QTest::newRow("units") << QStringLiteral("m\u00b3 / \u00b0C");
    QTest::newRow("cyrillic") << QStringLiteral("\u0422\u0435\u043c\u043f\u0435\u0440\u0430\u0442\u0443\u0440\u0430");
    QTest::newRow("supplementary") << QString::fromUtf8("\xf0\x9f\x8c\xa1");
    QTest::newRow("embedded-null") << QString::fromUtf8("a\0\xc2\xb3", 4);
}

///
/// \brief OPC UA strings and string NodeIds decode UTF-8 independently of the system code page.
///
void TestTypesConverter::utf8StringConversions()
{
    QFETCH(QString, text);
    const QByteArray bytes = text.toUtf8();
    UA_String string;
    string.length = size_t(bytes.size());
    string.data = reinterpret_cast<UA_Byte *>(const_cast<char *>(bytes.constData()));
    QCOMPARE(QUaTypesConverter::uaStringToQString(string), text);

    UA_NodeId id = UA_NODEID_NULL;
    id.namespaceIndex = 2;
    id.identifierType = UA_NODEIDTYPE_STRING;
    id.identifier.string = string;
    QCOMPARE(QUaTypesConverter::nodeIdToQString(id), QStringLiteral("ns=2;s=") + text);
}

///
/// \brief Checks that open62541 can copy floating-point arrays directly on Apple Silicon.
///
void TestTypesConverter::nativeFloatingPointEncoding()
{
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_ARM_64)
    // Check both the consumer's headers and the linked library.
    QVERIFY(UA_BINARY_OVERLAYABLE_FLOAT);
    QVERIFY(UA_TYPES[UA_TYPES_FLOAT].overlayable);
    QVERIFY(UA_TYPES[UA_TYPES_DOUBLE].overlayable);
#else
    QSKIP("Requires macOS on ARM64");
#endif
}

void TestTypesConverter::scalarRoundTrip_data()
{
    QTest::addColumn<QVariant>("value");
    QTest::addColumn<int>("uaTypeIndex");

    const QDateTime time(QDate(2026, 10, 2), QTime(12, 30, 15, 250), QTimeZone::UTC);

    QTest::newRow("bool") << QVariant(true) << int(UA_TYPES_BOOLEAN);
    QTest::newRow("sbyte") << QVariant::fromValue(qint8(-5)) << int(UA_TYPES_SBYTE);
    QTest::newRow("byte") << QVariant::fromValue(quint8(200)) << int(UA_TYPES_BYTE);
    QTest::newRow("int16") << QVariant::fromValue(qint16(-1234)) << int(UA_TYPES_INT16);
    QTest::newRow("uint16") << QVariant::fromValue(quint16(65000)) << int(UA_TYPES_UINT16);
    QTest::newRow("int32") << QVariant(qint32(-123456)) << int(UA_TYPES_INT32);
    QTest::newRow("uint32") << QVariant(quint32(4000000000u)) << int(UA_TYPES_UINT32);
    QTest::newRow("int64") << QVariant(qint64(-9000000000LL)) << int(UA_TYPES_INT64);
    QTest::newRow("uint64") << QVariant(quint64(18000000000ULL)) << int(UA_TYPES_UINT64);
    QTest::newRow("float") << QVariant(1.5f) << int(UA_TYPES_FLOAT);
    QTest::newRow("double") << QVariant(3.25) << int(UA_TYPES_DOUBLE);
    QTest::newRow("string") << QVariant(QStringLiteral("Grüße")) << int(UA_TYPES_STRING);
    QTest::newRow("datetime") << QVariant(time) << int(UA_TYPES_DATETIME);
    QTest::newRow("guid") << QVariant(QUuid(QStringLiteral("{72962b91-fa75-4ae6-8d28-b404dc7daf63}")))
                          << int(UA_TYPES_GUID);
    QTest::newRow("nodeid") << QVariant::fromValue(QUaNodeId(2, QStringLiteral("x"))) << int(UA_TYPES_NODEID);
    QTest::newRow("qualifiedname") << QVariant::fromValue(QUaQualifiedName(1, QStringLiteral("Name")))
                                   << int(UA_TYPES_QUALIFIEDNAME);
    QTest::newRow("localizedtext") << QVariant::fromValue(QUaLocalizedText(QStringLiteral("en"), QStringLiteral("Text")))
                                   << int(UA_TYPES_LOCALIZEDTEXT);
}

///
/// \brief Each supported scalar gets the matching UA builtin type and converts back unchanged.
///
void TestTypesConverter::scalarRoundTrip()
{
    QFETCH(QVariant, value);
    QFETCH(int, uaTypeIndex);

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(value);
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    const bool isScalar = UA_Variant_isScalar(&uaValue);
    const UA_DataType *type = uaValue.type;
    UA_Variant_clear(&uaValue);

    QVERIFY(isScalar);
    QCOMPARE(type, &UA_TYPES[uaTypeIndex]);
    QCOMPARE(back.metaType(), value.metaType());
    QCOMPARE(back, value);
}

///
/// \brief Regression: a QUaStatusCode lost its value (became Good) when converted to a UA variant.
///
void TestTypesConverter::statusCodePreservesTypeAndValue()
{
    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(
        QVariant::fromValue(QUaStatusCode(UA_STATUSCODE_BADNOTFOUND)));
    const UA_DataType *type = uaValue.type;
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(type, &UA_TYPES[UA_TYPES_STATUSCODE]);
    QCOMPARE(back.metaType(), QMetaType::fromType<QUaStatusCode>());
    QCOMPARE(back.toUInt(), UA_STATUSCODE_BADNOTFOUND);
}

///
/// \brief Regression: with the full namespace zero QByteArray was mapped to ImagePNG instead of ByteString.
///
void TestTypesConverter::byteArrayMapsToByteString()
{
    const QByteArray bytes("\x00\x10\x20", 3);

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(bytes);
    const UA_DataType *type = uaValue.type;
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(type, &UA_TYPES[UA_TYPES_BYTESTRING]);
    QCOMPARE(QUaTypesConverter::uaTypeFromQType(QMetaType::QByteArray), &UA_TYPES[UA_TYPES_BYTESTRING]);
    QCOMPARE(back.toByteArray(), bytes);
}

///
/// \brief Values typed as a subtype of a built-in type, as open62541 types them for a variable of that data type,
///        read as the built-in type.
///
void TestTypesConverter::builtInSubtypeIsReadAsBuiltInType()
{
    UA_Duration duration = 2.5;
    UA_Variant scalar;
    UA_Variant_setScalar(&scalar, &duration, &UA_TYPES[UA_TYPES_DURATION]);
    UA_Duration durations[] = { 1.0, 2.0 };
    UA_Variant array;
    UA_Variant_setArray(&array, durations, 2, &UA_TYPES[UA_TYPES_DURATION]);

    const QVariant scalarBack = QUaTypesConverter::uaVariantToQVariant(scalar);
    const QVariant arrayBack = QUaTypesConverter::uaVariantToQVariant(array);

    QCOMPARE(scalarBack.metaType().id(), int(QMetaType::Double));
    QCOMPARE(scalarBack.toDouble(), 2.5);
    QCOMPARE(arrayBack.value<QList<double>>(), QList<double>({ 1.0, 2.0 }));
}

///
/// \brief A list becomes a one-dimensional UA array of the element type.
///
void TestTypesConverter::listRoundTrip()
{
    const QList<int> list = { 1, -2, 3 };

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant::fromValue(list));
    const size_t length = uaValue.arrayLength;
    const UA_DataType *type = uaValue.type;
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(length, size_t(3));
    QCOMPARE(type, &UA_TYPES[UA_TYPES_INT32]);
    QCOMPARE(back.value<QList<int>>(), list);
}

///
/// \brief The array type of the result is chosen by the caller.
///
void TestTypesConverter::arrayCanBeReadAsVector()
{
    const QList<double> list = { 0.5, 1.5 };
    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant::fromValue(list));

    const QVariant asVector = QUaTypesConverter::uaVariantToQVariant(uaValue, QUaTypesConverter::ArrayType::QVector);
    UA_Variant_clear(&uaValue);

    QVERIFY(QUaTypesConverter::isQTypeArray(asVector.metaType()));
    QCOMPARE(asVector.value<QVector<double>>(), QVector<double>({ 0.5, 1.5 }));
}

///
/// \brief A list of rows is one OPC UA array with the ArrayDimensions of the rows, the last index varying fastest.
///
void TestTypesConverter::matrixIsEncodedRowMajor()
{
    const QVariantList rows = { QVariant::fromValue(QList<int>{ 1, 2, 3 }), QVariant::fromValue(QList<int>{ 4, 5, 6 }) };

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(rows);
    const QList<int> data(static_cast<UA_Int32 *>(uaValue.data), static_cast<UA_Int32 *>(uaValue.data) + uaValue.arrayLength);
    const QVector<quint32> dimensions(uaValue.arrayDimensions, uaValue.arrayDimensions + uaValue.arrayDimensionsSize);
    const UA_DataType *type = uaValue.type;
    UA_Variant_clear(&uaValue);

    QCOMPARE(type, &UA_TYPES[UA_TYPES_INT32]);
    QCOMPARE(data, QList<int>({ 1, 2, 3, 4, 5, 6 }));
    QCOMPARE(dimensions, QVector<quint32>({ 2, 3 }));
}

///
/// \brief A matrix is read back as a QVariantList of rows, each row of the type one-dimensional arrays are read as.
///
void TestTypesConverter::matrixRoundTrip()
{
    const QVariantList rows = { QVariantList{ 0.5, 1.5 }, QVariantList{ 2.5, 3.5 }, QVariantList{ 4.5, 5.5 } };

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(rows);
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    const QVariant backAsVectors = QUaTypesConverter::uaVariantToQVariant(uaValue, QUaTypesConverter::ArrayType::QVector);
    UA_Variant_clear(&uaValue);

    const QVariantList backRows = back.value<QVariantList>();
    QCOMPARE(backRows.count(), 3);
    QCOMPARE(backRows.at(0).value<QList<double>>(), QList<double>({ 0.5, 1.5 }));
    QCOMPARE(backRows.at(2).value<QList<double>>(), QList<double>({ 4.5, 5.5 }));
    QCOMPARE(backAsVectors.value<QVariantList>().at(1).value<QVector<double>>(), QVector<double>({ 2.5, 3.5 }));
}

void TestTypesConverter::threeDimensionalArrayRoundTrip()
{
    QVariantList cube;
    for (int i = 0; i < 2; i++)
    {
        QVariantList plane;
        for (int j = 0; j < 3; j++)
        {
            plane << QVariant::fromValue(QStringList{ QStringLiteral("%1%2a").arg(i).arg(j), QStringLiteral("%1%2b").arg(i).arg(j) });
        }
        cube << QVariant(plane);
    }

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(cube);
    const QVector<quint32> dimensions(uaValue.arrayDimensions, uaValue.arrayDimensions + uaValue.arrayDimensionsSize);
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(dimensions, QVector<quint32>({ 2, 3, 2 }));
    const QVariantList secondPlane = back.value<QVariantList>().at(1).value<QVariantList>();
    QCOMPARE(secondPlane.count(), 3);
    QCOMPARE(secondPlane.at(2).value<QStringList>(), QStringList({ QStringLiteral("12a"), QStringLiteral("12b") }));
}

void TestTypesConverter::nonRectangularNestingIsNotMatrix_data()
{
    QTest::addColumn<QVariant>("value");

    QTest::newRow("scalar") << QVariant(1);
    QTest::newRow("string") << QVariant(QStringLiteral("abc"));
    QTest::newRow("one dimension") << QVariant(QVariantList{ 1, 2 });
    QTest::newRow("ragged rows") << QVariant(QVariantList{ QVariantList{ 1, 2 }, QVariantList{ 3 } });
    QTest::newRow("mixed depth") << QVariant(QVariantList{ QVariantList{ 1, 2 }, 3 });
    QTest::newRow("empty rows") << QVariant(QVariantList{ QVariantList{}, QVariantList{} });
}

void TestTypesConverter::nonRectangularNestingIsNotMatrix()
{
    QFETCH(QVariant, value);
    QVariantList values;
    QVector<quint32> dimensions;

    QVERIFY(!QUaTypesConverter::flattenMatrix(value, values, dimensions));
    QVERIFY(values.isEmpty());
    QVERIFY(dimensions.isEmpty());
}

///
/// \brief ArrayDimensions that do not describe the array length cannot shape it, so the flat array is returned.
///
void TestTypesConverter::inconsistentArrayDimensionsAreReadFlat()
{
    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant::fromValue(QList<int>{ 1, 2, 3 }));
    QUaTypesConverter::setVariantArrayDimensions(uaValue, { 2, 2 });

    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(back.value<QList<int>>(), QList<int>({ 1, 2, 3 }));
}

///
/// \brief Structures of open62541 without a dedicated Qt type, such as Range, convert from and to QUaStructure.
///
void TestTypesConverter::builtinStructureRoundTrip()
{
    QUaStructure range(QUaNodeId(0, quint32(UA_NS0ID_RANGE)));
    range.setField(QStringLiteral("Low"), 0.5);
    range.setField(QStringLiteral("High"), 9.5);

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant::fromValue(range));
    const UA_DataType *type = uaValue.type;
    const double high = type == &UA_TYPES[UA_TYPES_RANGE] ? static_cast<UA_Range *>(uaValue.data)->high : 0.0;
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(type, &UA_TYPES[UA_TYPES_RANGE]);
    QCOMPARE(high, 9.5);
    QCOMPARE(back.value<QUaStructure>(), range);
}

///
/// \brief An ExtensionObject open62541 could not decode has no Qt value, while a decoded one gives its content.
///
void TestTypesConverter::undecodedExtensionObjectIsInvalid()
{
    UA_ExtensionObject encoded;
    UA_ExtensionObject_init(&encoded);
    encoded.encoding = UA_EXTENSIONOBJECT_ENCODED_BYTESTRING;
    UA_Variant encodedValue;
    UA_Variant_setScalar(&encodedValue, &encoded, &UA_TYPES[UA_TYPES_EXTENSIONOBJECT]);
    UA_Double number = 2.5;
    UA_ExtensionObject decoded;
    UA_ExtensionObject_setValueNoDelete(&decoded, &number, &UA_TYPES[UA_TYPES_DOUBLE]);
    UA_Variant decodedValue;
    UA_Variant_setScalar(&decodedValue, &decoded, &UA_TYPES[UA_TYPES_EXTENSIONOBJECT]);

    QVERIFY(!QUaTypesConverter::uaVariantToQVariant(encodedValue).isValid());
    QCOMPARE(QUaTypesConverter::uaVariantToQVariant(decodedValue), QVariant(2.5));
}

///
/// \brief Regression: an invalid QDateTime was written as an arbitrary UA_DateTime instead of the OPC UA null date.
///
void TestTypesConverter::invalidDateTimeIsNullUaDateTime()
{
    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant(QDateTime()));
    const UA_DateTime uaTime = *static_cast<UA_DateTime *>(uaValue.data);
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QCOMPARE(uaTime, (std::numeric_limits<qint64>::min)());
    QVERIFY(!back.toDateTime().isValid());
}

void TestTypesConverter::extremeUaDateTimeIsInvalid_data()
{
    QTest::addColumn<qint64>("uaTime");

    QTest::newRow("min") << (std::numeric_limits<qint64>::min)();
    QTest::newRow("max") << (std::numeric_limits<qint64>::max)();
}

///
/// \brief OPC UA 1.05 part 6, 5.1.4: the minimum and maximum UA_DateTime values mean "no date".
///
void TestTypesConverter::extremeUaDateTimeIsInvalid()
{
    QFETCH(qint64, uaTime);
    UA_DateTime time = uaTime;
    UA_Variant uaValue;
    UA_Variant_setScalar(&uaValue, &time, &UA_TYPES[UA_TYPES_DATETIME]);

    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);

    QCOMPARE(back.metaType(), QMetaType::fromType<QDateTime>());
    QVERIFY(!back.toDateTime().isValid());
}

void TestTypesConverter::dateTimeIsReadAsUtc()
{
    const QDateTime local(QDate(2026, 10, 2), QTime(12, 0), QTimeZone::LocalTime);

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant(local));
    const QDateTime back = QUaTypesConverter::uaVariantToQVariant(uaValue).toDateTime();
    UA_Variant_clear(&uaValue);

    QCOMPARE(back.timeSpec(), Qt::UTC);
    QCOMPARE(back, local);
}

///
/// \brief An array is written only when every element converts to the type of the first one.
///
void TestTypesConverter::arrayWithInconvertibleElementIsEmpty()
{
    const QVariantList list = { 1, QVariant::fromValue(QUaNodeId(1, QStringLiteral("x"))) };

    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(list);
    const bool empty = UA_Variant_isEmpty(&uaValue);
    UA_Variant_clear(&uaValue);

    QVERIFY(empty);
}

///
/// \brief A null QVariant is an empty UA variant and converts back to an invalid QVariant.
///
void TestTypesConverter::emptyVariantIsEmpty()
{
    UA_Variant uaValue = QUaTypesConverter::uaVariantFromQVariant(QVariant());
    const bool empty = UA_Variant_isEmpty(&uaValue);
    const QVariant back = QUaTypesConverter::uaVariantToQVariant(uaValue);
    UA_Variant_clear(&uaValue);

    QVERIFY(empty);
    QVERIFY(!back.isValid());
}

///
/// \brief NodeId strings parse into open62541 NodeIds and format back identically.
///
void TestTypesConverter::nodeIdStringConversions()
{
    UA_NodeId numeric = QUaTypesConverter::nodeIdFromQString(QStringLiteral("ns=1;i=1001"));
    UA_NodeId text = QUaTypesConverter::nodeIdFromQString(QStringLiteral("ns=2;s=Plant/Line"));
    const UA_NodeId empty = QUaTypesConverter::nodeIdFromQString(QString());

    QCOMPARE(numeric.namespaceIndex, UA_UInt16(1));
    QCOMPARE(numeric.identifier.numeric, UA_UInt32(1001));
    QCOMPARE(QUaTypesConverter::nodeIdToQString(text), QStringLiteral("ns=2;s=Plant/Line"));
    QVERIFY(UA_NodeId_isNull(&empty));

    UA_NodeId_clear(&numeric);
    UA_NodeId_clear(&text);
}

///
/// \brief Builtin types report their UA_TYPES index; unknown ones report UA_TYPES_COUNT.
///
void TestTypesConverter::typeIndexOfBuiltinAndUnknownTypes()
{
    QCOMPARE(QUaTypesConverter::uaTypeIndex(&UA_TYPES[UA_TYPES_DOUBLE]), UA_UInt32(UA_TYPES_DOUBLE));
    QCOMPARE(QUaTypesConverter::uaTypeIndex(nullptr), UA_UInt32(UA_TYPES_COUNT));

    UA_DataType customEnum = UA_TYPES[UA_TYPES_INT32];
    customEnum.typeKind = UA_DATATYPEKIND_ENUM;
    QCOMPARE(QUaTypesConverter::uaTypeIndex(&customEnum), UA_UInt32(UA_TYPES_INT32));
    QCOMPARE(QUaTypesConverter::uaTypeToQType(&customEnum), QMetaType::Int);
}

///
/// \brief List metatypes are recognised as arrays and resolve to their element type.
///
void TestTypesConverter::arrayTypeHelpers()
{
    QVERIFY(QUaTypesConverter::isQTypeArray(QMetaType::fromType<QList<quint16>>()));
    QVERIFY(!QUaTypesConverter::isQTypeArray(QMetaType::fromType<quint16>()));
    QCOMPARE(QUaTypesConverter::getQArrayType(QMetaType::fromType<QList<quint16>>()), QMetaType::UShort);
    QVERIFY(QUaTypesConverter::canConvertQVariantList(QVariantList({ 1, 2 })));
}

///
/// \brief A localized text list converts to a '\a'-separated string and back.
///
void TestTypesConverter::localizedTextListStringRoundTrip()
{
    const QList<QUaLocalizedText> list = {
        QUaLocalizedText(QStringLiteral("en"), QStringLiteral("One")),
        QUaLocalizedText(QStringLiteral("de"), QStringLiteral("Zwei"))
    };

    const QString text = QVariant::fromValue(list).toString();
    QCOMPARE(text.count(QLatin1Char('\a')), 1);

    const QList<QUaLocalizedText> restored = QVariant(text).value<QList<QUaLocalizedText>>();
    QCOMPARE(restored, list);
}

QTEST_GUILESS_MAIN(TestTypesConverter)

#include "test_typesconverter.moc"
