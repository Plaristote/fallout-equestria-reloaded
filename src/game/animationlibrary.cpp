#include "globals.h"
#include "animationlibrary.h"
#include "utils/layeredspritesheet.h"
#include <QRegularExpression>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QDebug>

QString preRenderRoot();
const QImage nullImage;

QmlSpriteAnimation::QmlSpriteAnimation(QObject* parent) : QObject(parent)
{
  connect(this, &QmlSpriteAnimation::frameCountChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::frameIntervalChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::firstFramePositionChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::sourceChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::nameChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::repeatChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::reverseChanged, this, &QmlSpriteAnimation::animationChanged);
  connect(this, &QmlSpriteAnimation::clippedRectChanged, this, &QmlSpriteAnimation::animationChanged);
}

void QmlSpriteAnimation::initialize(const QString& group, const QString& newName)
{
  this->group = group;
  this->oldName = newName;
  SpriteAnimation::operator=(AnimationLibrary::get()->getAnimation(group, newName));
  emit frameIntervalChanged();
  emit frameCountChanged();
  emit firstFramePositionChanged();
  emit sourceChanged();
  emit nameChanged();
  emit repeatChanged();
  emit clippedRectChanged();
  emit reverseChanged();
}

bool QmlSpriteAnimation::hasChanged() const
{
  const SpriteAnimation& self = static_cast<const SpriteAnimation&>(*this);
  const SpriteAnimation other = AnimationLibrary::get()->getAnimation(group, oldName);

  return self.name                     != other.name ||
         self.repeat                   != other.repeat ||
         toRelativeSource(self.source) != toRelativeSource(other.source) ||
         self.frameInterval            != other.frameInterval ||
         self.frameCount               != other.frameCount ||
         self.firstFramePosition       != other.firstFramePosition ||
         self.clippedRect.size()       != other.clippedRect.size() ||
         self.reverse                  != other.reverse;
}

QRect QmlSpriteAnimation::rectForFrame(int index) const
{
  if (frameCount > 1)
  {
    auto x = this->getOffset().x(); auto width  = this->clippedRect.width();
    auto y = this->getOffset().y(); auto height = this->clippedRect.height();
    auto count = this->frameCount;
    auto frameX = x + (this->reverse ? width * (count - 1) - (width * index) : width * index);

    return QRect(frameX, y, width, height);
  }
  return QRect(firstFramePosition, clippedRect.size());
}

QPoint QmlSpriteAnimation::getOffset() const
{
  if (reverse && frameCount > 1)
  {
    return QPoint(
     firstFramePosition.x() - clippedRect.width() * (frameCount - 1),
     firstFramePosition.y()
    );
  }
  return firstFramePosition;
}

void QmlSpriteAnimation::setOffset(QPoint newVal)
{
  if (reverse && frameCount > 1)
  {
    firstFramePosition = QPoint(
      newVal.x() + clippedRect.width() * (frameCount - 1),
      newVal.y()
    );
  }
  else
    firstFramePosition = newVal;
  emit firstFramePositionChanged();
}

QString QmlSpriteAnimation::getRelativeSource() const
{
  return toRelativeSource(source);
}

QString QmlSpriteAnimation::toRelativeSource(const QString& absolutePath)
{
  return QString(absolutePath).replace(ASSETS_PATH + "sprites/", "");
}

AnimationLibrary* AnimationLibrary::self = nullptr;

AnimationLibrary::AnimationLibrary(QObject *parent) : QObject(parent)
{
  self = this;
}

AnimationLibrary::~AnimationLibrary()
{
  self = nullptr;
}

void AnimationLibrary::initialize()
{
  QFile sourceFile(ASSETS_PATH + "/sprites.json");

  if (sourceFile.open(QIODevice::ReadOnly))
  {
    data = QJsonDocument::fromJson(sourceFile.readAll()).object();

    sourceFile.close();
    for (const QString& groupName : data.keys())
    {
      QJsonObject groupObject = data[groupName].toObject();
      QString defaultTexture = groupObject["defaultSource"].toString();

      if (!defaultTexture.isEmpty() && textures.indexOf(defaultTexture) < 0)
        textures << defaultTexture;
      for (const QString& animationName : groupObject.keys())
      {
        QString source = groupObject[animationName].toObject()["source"].toString();

        if (!source.isEmpty() && textures.indexOf(source) < 0)
          textures << source;
      }
    }
    for (const auto& texture : textures)
    {
      const QString texturePath(ASSETS_PATH + "sprites/" + texture);
      if (QFile::exists(texturePath))
        images.insert(texturePath, QImage(texturePath));
      else
        qDebug() << "!! Missing texture" << texturePath;
    }
    emit initialized();
  }
  else
    qDebug() << "!! Could not load sprites.json";
}

const QImage& AnimationLibrary::getImage(const QString& group, const QString& animation) const
{
  return getImage(getAnimation(group, animation).source);
}

const QImage& AnimationLibrary::getImage(const QString& source) const
{
  const auto iterator = images.constFind(source);

  if (iterator == images.end())
  {
    qDebug() << "Could not find Image for picture" << source << "in" << images.keys();
    qDebug() << "No source for animation" << source;
    return nullImage;
  }
  return *iterator;
}

static SpriteAnimation makeDefaultSpriteAnimation(const QString& animation, const QString& defaultSource)
{
  SpriteAnimation object;

  object.name = animation;
  if (defaultSource.length() > 0)
    object.source = ASSETS_PATH + "sprites/" + defaultSource;
  object.repeat = false;
  object.frameCount = 1;
  object.frameInterval = 0;
  object.firstFramePosition = QPoint(0, 0);
  object.clippedRect = QRect(0, 0, 0, 0);
  return object;
}

static QPoint getFirstFramePosition(SpriteAnimation& sprite, const QJsonObject& data)
{
  QPoint point(data["offsetX"].toInt(0), data["offsetY"].toInt(0));

  if (sprite.reverse && sprite.frameCount > 1)
    point.rx() += data["width"].toInt() * (sprite.frameCount - 1);
  return point;
}

SpriteAnimation AnimationLibrary::getAnimation(const QString &group, const QString &animation) const
{
  SpriteAnimation object;
  auto groupData = data[group];
  auto animationData = groupData[animation];
  auto defaultSource = groupData["defaultSource"].toString();

  if (!groupData["cloneOf"].isUndefined())
  {
    defaultSource = groupData["defaultSource"].toString();
    groupData     = data[groupData["cloneOf"].toString()].toObject();
    animationData = groupData[animation];
  }
  if (animationData.isObject())
  {
    QString relativeSource = animationData["source"].toString();

    if (relativeSource.isEmpty())
      relativeSource = defaultSource;
    object.name          = animation;
    if (QFileInfo(relativeSource).isAbsolute())
      object.source      = relativeSource;
    else
      object.source      = ASSETS_PATH + "sprites/" + relativeSource;
    object.repeat        = animationData["repeat"].toBool(false);
    object.frameCount    = animationData["frameCount"].toInt(1);
    object.frameInterval = animationData["frameInterval"].toInt(100);
    object.reverse       = animationData["reverse"].toBool();
    object.firstFramePosition = getFirstFramePosition(object, animationData.toObject());
    object.clippedRect.setX(object.firstFramePosition.x());
    object.clippedRect.setY(object.firstFramePosition.y());
    object.clippedRect.setWidth(animationData["width"].toInt());
    object.clippedRect.setHeight(animationData["height"].toInt());
  }
  else if (groupData["idle"].isObject())
    return getAnimation(group, "idle");
  else if (groupData["idle-down"].isObject())
    return getAnimation(group, "idle-down");
  else
    return makeDefaultSpriteAnimation(animation, defaultSource);
  return object;
}

bool AnimationLibrary::hasAnimation(const QString& group, const QString& animation) const
{
  SpriteAnimation object;
  auto groupData = data[group];
  auto animationData = groupData[animation];
  auto defaultSource = groupData["defaultSource"].toString();

  if (!groupData["cloneOf"].isUndefined())
  {
    defaultSource = groupData["defaultSource"].toString();
    groupData     = data[groupData["cloneOf"].toString()].toObject();
    animationData = groupData[animation];
  }
  return animationData.isObject();
}

QString AnimationLibrary::getDefaultSource(const QString& group) const
{
  auto groupData = data[group].toObject();

  return groupData["defaultSource"].toString();
}

void AnimationLibrary::setDefaultSource(const QString& group, const QString& defaultSource)
{
  auto groupData = data[group].toObject();

  groupData.insert("defaultSource", defaultSource);
  data[group] = groupData;
}

void AnimationLibrary::setAnimation(const QString& group, const QString& name, QmlSpriteAnimation* animation)
{
  if (name.length() > 0)
  {
    auto groupData = data[group].toObject();
    QString defaultSource = groupData["defaultSource"].toString();

    if (!groupData["cloneOf"].isString())
      setAnimationWithDefaultSource(group, name, animation, defaultSource);
    else
      setAnimationWithDefaultSource(groupData["cloneOf"].toString(), name, animation, defaultSource);
  }
}

void AnimationLibrary::setAnimationWithDefaultSource(const QString &group, const QString &name, QmlSpriteAnimation* animation, const QString &defaultSource)
{
  if (name.length() > 0)
  {
    auto groupData = data[group].toObject();

    if (!groupData["cloneOf"].isString())
    {
      QJsonObject animationData;
      QString     source = animation->getRelativeSource();

      if (source == defaultSource || source.length() == 0)
        animationData.remove("source");
      else
        animationData["source"] = source;
      if (animation->reverse)
        animationData["reverse"] = true;
      else
        animationData.remove("reserve");
      animationData["repeat"] = animation->repeat;
      animationData["frameCount"] = animation->frameCount;
      animationData["frameInterval"] = animation->frameInterval;
      animationData["offsetX"] = animation->firstFramePosition.x();
      animationData["offsetY"] = animation->firstFramePosition.y();
      animationData["width"] = animation->clippedRect.width();
      animationData["height"] = animation->clippedRect.height();
      groupData.remove(name);
      groupData.insert(animation->name, animationData);
      groupData.remove("cloneOf");
      data[group] = groupData;
    }
    else
      setAnimationWithDefaultSource(groupData["cloneOf"].toString(), name, animation, defaultSource);
  }

}

void AnimationLibrary::save()
{
  QFile sourceFile(ASSETS_PATH + "sprites.json");

  if (sourceFile.open(QIODevice::WriteOnly))
  {
    QJsonDocument document(data);
    sourceFile.write(document.toJson());
    sourceFile.close();
  }
}

void AnimationLibrary::remove(const QString &group, const QString &name)
{
  auto groupData = data[group].toObject();
  int minKeys = groupData.contains("defaultSource") ? 1 : 0;

  groupData.remove(name);
  if (groupData.keys().length() > minKeys)
    data[group] = groupData;
  else
    data.remove(group);
  save();
}

QStringList AnimationLibrary::getGroups() const
{
  return data.keys();
}

QStringList AnimationLibrary::getAnimationList(const QString& group) const
{
  auto groupData = data[group].toObject();
  auto list = groupData.keys();

  list.removeAll("defaultSource");
  if (list.contains("cloneOf"))
    return getAnimationList(groupData["cloneOf"].toString());
  return list;
}

const QString& AnimationLibrary::prerenderPath()
{
  static const QString value = preRenderRoot() + "spritesheets/";
  return value;
}

void registerPrerenderedSpritesheet(const QString& baseName, const QString& cloneOf)
{
  const QDir    armors(ASSETS_PATH + "sprites/armors");

  for (const QString& armorSource : armors.entryList())
  {
    const QString armorName = QString(armorSource).replace(QRegularExpression("\\..{3,4}$"), "");
    const QString finalName = baseName + '-' + armorName;

    QJsonObject spriteData;

    spriteData["defaultSource"] = AnimationLibrary::prerenderPath() + finalName + ".png";
    spriteData["cloneOf"] = cloneOf;
    qDebug() << "registerPrerenderedSpritesheet" << spriteData["defaultSource"].toString();
  }
}

QString AnimationLibrary::getCharacterSpriteName(const CharacterSpriteDescriptor& descriptor) const
{
  QStringList parts;

  parts << descriptor.base << descriptor.bodyColor.name(QColor::HexArgb).mid(1)
        << descriptor.hair << descriptor.hairColor.name(QColor::HexArgb).mid(1);
  parts << "static"  << (descriptor.baseStaticColor.isEmpty() ? "blank" : descriptor.baseStaticColor);
  parts << "overlay" << (descriptor.overLayer.isEmpty()       ? "blank" : descriptor.overLayer);
  parts << "armor"   << (descriptor.armor.isEmpty()           ? "blank" : descriptor.armor);
  if (!descriptor.customLayers.isEmpty())
    parts << "layers" << descriptor.customLayers.join('+');
  return parts.join('-');
}

// Bump this whenever the way spritesheets are composed changes, so that cached files get rebuilt
static const int characterSpriteGeneratorVersion = 2;

namespace
{
  struct SpriteLayer
  {
    QString path;            // resolved file path, empty when the asset is missing
    QString requestedPath;
    QColor  tint;
    bool    optional = false;
  };
}

static QString resolveImagePath(const QString& path)
{
  if (QFileInfo(path).isFile())
    return path;
  for (const QByteArray& format : QImageReader::supportedImageFormats())
  {
    const QString candidate = path + '.' + QString::fromLatin1(format);

    if (QFileInfo(candidate).isFile())
      return candidate;
  }
  return QString();
}

static QList<SpriteLayer> characterSpriteLayers(const CharacterSpriteDescriptor& descriptor)
{
  const QString root = ASSETS_PATH + "sprites/characters/";
  QList<SpriteLayer> layers;
  auto add = [&layers](const QString& path, QColor tint = QColor(), bool optional = false)
  {
    layers << SpriteLayer{resolveImagePath(path), path, tint, optional};
  };

  const QString& equipmentBase = descriptor.equipmentBase.isEmpty() ? descriptor.base : descriptor.equipmentBase;

  add(root + descriptor.base + "-shadow.png", QColor(), true);
  add(root + descriptor.base + ".png", descriptor.bodyColor);
  if (!descriptor.baseStaticColor.isEmpty())
    add(root + descriptor.baseStaticColor + ".png");
  if (!descriptor.armor.isEmpty())
    add(root + "armors/" + equipmentBase + '/' + descriptor.armor);
  for (const QString& layer : descriptor.customLayers)
    add(root + equipmentBase + '/' + layer);
  if (!descriptor.hair.isEmpty())
    add(root + "hairstyles/" + descriptor.hair + ".png", descriptor.hairColor);
  if (!descriptor.overLayer.isEmpty())
    add(root + descriptor.overLayer + ".png", descriptor.bodyColor);
  return layers;
}

QString AnimationLibrary::getCharacterSpriteFilepath(const CharacterSpriteDescriptor& descriptor) const
{
  QCryptographicHash hash(QCryptographicHash::Sha1);

  hash.addData(QByteArray::number(characterSpriteGeneratorVersion));
  hash.addData(getCharacterSpriteName(descriptor).toUtf8());
  for (const SpriteLayer& layer : characterSpriteLayers(descriptor))
  {
    const QFileInfo info(layer.path);

    hash.addData(layer.path.toUtf8());
    if (!layer.path.isEmpty())
    {
      hash.addData(QByteArray::number(info.size()));
      hash.addData(QByteArray::number(info.lastModified().toMSecsSinceEpoch()));
    }
  }
  return prerenderPath() + descriptor.base + '-' + QString::fromLatin1(hash.result().toHex())
       + '.' + getCharacterSpriteFormat();
}

bool AnimationLibrary::prerenderCharacterSpriteSheet(const CharacterSpriteDescriptor& descriptor, const QString& filepath) const
{
  const QString basePath = resolveImagePath(ASSETS_PATH + "sprites/characters/" + descriptor.base + ".png");
  const QImage  baseImage(basePath);

  if (baseImage.isNull())
  {
    qWarning() << "!! Cannot build character spritesheet, missing base image for" << descriptor.base;
    return false;
  }

  LayeredSpriteSheet spritesheet(baseImage.size());

  for (const SpriteLayer& layer : characterSpriteLayers(descriptor))
  {
    const QImage image = layer.path.isEmpty() ? QImage() : QImage(layer.path);

    if (!image.isNull())
    {
      spritesheet.addLayer(image);
      spritesheet.addColorLayer(layer.tint, image);
    }
    else if (!layer.optional)
      qWarning() << "!! Missing character sprite layer" << layer.requestedPath;
  }
  QDir().mkpath(prerenderPath());
  if (spritesheet.save(filepath, getCharacterSpriteFormat()))
    return true;
  qWarning() << "!! Could not write character spritesheet" << filepath;
  return false;
}

void AnimationLibrary::registerCharacterSpriteSheet(const CharacterSpriteDescriptor& descriptor)
{
  const QString name = getCharacterSpriteName(descriptor);

  if (!data[name].isObject())
  {
    const QString filepath = getCharacterSpriteFilepath(descriptor);
    QJsonObject   spriteData;

    if (!QFile::exists(filepath) && !prerenderCharacterSpriteSheet(descriptor, filepath))
      return ;
    spriteData["defaultSource"] = filepath;
    spriteData["cloneOf"]       = descriptor.cloneOf;
    data[name] = spriteData;
    textures << filepath;
    images.insert(filepath, QImage(filepath));
  }
}
