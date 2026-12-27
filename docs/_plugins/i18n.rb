# frozen_string_literal: true

require 'json'

# Translations of the documentation. The pages are Markdown files, their texts are keys translated with the tag
# {% t some.key %} (or the filter {{ 'some.key' | t }}), the strings are in the JSON files of _i18n/, one per language:
#
#   { "name": "English",
#     "config": { ... },        overrides of _config.yml (description, back_to_top_text, ...)
#     "strings": { "key": "text" or ["lines", "of", "text"] } }
#
# A string is Markdown, it is rendered by Liquid (so it can contain {% link %} tags). The front matter values "title",
# "parent" and "grand_parent" can be a key. A key missing in a language uses the string of the default language.
#
# The languages are listed in the "i18n" option of _config.yml. Each language is a full site: the default language is
# built at the root of the destination, the others are built by a child site in <destination>/<lang> (baseurl
# /<lang>), so the theme (navigation, search, breadcrumbs) never mixes the languages.
module ActsI18n
  DIR = '_i18n'
  FRONT_MATTER_KEYS = %w[title parent grand_parent].freeze

  def self.options(site)
    site.config['i18n'] || {}
  end

  def self.default(site)
    options(site)['default'] || 'en'
  end

  def self.languages(site)
    options(site)['languages'] || [default(site)]
  end

  # strict mode (option i18n.strict or the environment variable I18N_STRICT=1, used by the CI): a language must have
  # exactly the strings of the default language, otherwise the build fails
  def self.strict?(site)
    options(site)['strict'] == true || ENV['I18N_STRICT'] == '1'
  end

  def self.current(site)
    site.config['lang'] || default(site)
  end

  def self.read(site, lang)
    path = File.join(site.source, DIR, "#{lang}.json")
    JSON.parse(File.read(path, encoding: 'UTF-8'))
  rescue Errno::ENOENT
    raise Jekyll::Errors::FatalException, "i18n: missing #{DIR}/#{lang}.json"
  rescue JSON::ParserError => e
    raise Jekyll::Errors::FatalException, "i18n: invalid #{DIR}/#{lang}.json: #{e.message}"
  end

  # a string can be written as an array of lines
  def self.text(value)
    value.is_a?(Array) ? value.join("\n") : value.to_s
  end

  # baseurl of a language
  def self.base(site, lang, root_baseurl)
    lang == default(site) ? root_baseurl : "#{root_baseurl}/#{lang}"
  end

  # strings of the current language, completed with the ones of the default language
  def self.strings(site)
    site.config['i18n_strings'] || {}
  end

  def self.translate(site, key)
    value = strings(site)[key]
    if value.nil?
      Jekyll.logger.warn 'I18n:', "string not found: #{key}"
      return key
    end
    text(value)
  end
end

module Jekyll
  class I18nGenerator < Generator
    safe true
    priority :highest

    def generate(site)
      lang = ActsI18n.current(site)
      default = ActsI18n.default(site)
      data = ActsI18n.read(site, lang)
      base = lang == default ? data : ActsI18n.read(site, default)
      root_baseurl = site.config['i18n_root_baseurl'] || site.config['baseurl'].to_s

      site.config['lang'] = lang unless lang == default
      site.config['i18n_root_baseurl'] = root_baseurl
      Utils.deep_merge_hashes!(site.config, data['config'] || {})
      site.config['i18n_strings'] = (base['strings'] || {}).merge(data['strings'] || {})
      site.config['i18n_languages'] = ActsI18n.languages(site).map do |code|
        name = code == lang ? data['name'] : ActsI18n.read(site, code)['name']
        { 'code' => code, 'name' => name || code, 'base' => ActsI18n.base(site, code, root_baseurl), 'current' => code == lang }
      end
      # the other languages are built in a sub directory of the destination, don't clean it
      site.keep_files |= ActsI18n.languages(site).reject { |l| l == default }

      # keys of the front matter (the navigation uses them as the titles of the pages)
      strings = site.config['i18n_strings']
      site.pages.each do |page|
        ActsI18n::FRONT_MATTER_KEYS.each do |name|
          value = page.data[name]
          page.data[name] = ActsI18n.text(strings[value]) if value.is_a?(String) && strings.key?(value)
        end
      end

      return if lang == default

      untranslated = base['strings'].keys - (data['strings'] || {}).keys
      unknown = (data['strings'] || {}).keys - base['strings'].keys
      if ActsI18n.strict?(site) && !(untranslated.empty? && unknown.empty?)
        details = []
        details << "missing in #{lang}.json: #{untranslated.first(10).join(', ')}#{' ...' if untranslated.size > 10}" unless untranslated.empty?
        details << "not in #{default}.json: #{unknown.first(10).join(', ')}#{' ...' if unknown.size > 10}" unless unknown.empty?
        raise Jekyll::Errors::FatalException, "i18n strict: #{untranslated.size} string(s) missing, #{unknown.size} unknown (#{details.join('; ')})"
      end

      Jekyll.logger.info 'I18n:', "#{lang}: #{untranslated.size}/#{base['strings'].size} string(s) not translated" unless untranslated.empty?
    end
  end

  # {% t some.key %}
  class I18nTag < Liquid::Tag
    def initialize(tag_name, markup, tokens)
      super
      @key = markup.strip.delete_prefix('"').delete_suffix('"').delete_prefix("'").delete_suffix("'")
    end

    def render(context)
      ActsI18n.render(context, @key)
    end
  end

  module I18nFilter
    def t(key)
      ActsI18n.render(@context, key.to_s)
    end
  end
end

module ActsI18n
  # the strings can use Liquid (links to the pages, site data...), render them with the context of the page
  def self.render(context, key)
    site = context.registers[:site]
    value = translate(site, key)
    return value unless value.include?('{%') || value.include?('{{')

    Liquid::Template.parse(value).render(context)
  end
end

Liquid::Template.register_tag('t', Jekyll::I18nTag)
Liquid::Template.register_filter(Jekyll::I18nFilter)

# the default language is the root site, build the other languages in <destination>/<lang>
Jekyll::Hooks.register :site, :post_write do |site|
  next if site.config['i18n_child']

  ActsI18n.languages(site).each do |lang|
    next if lang == ActsI18n.default(site)

    Jekyll.logger.info 'I18n:', "building #{lang}"
    options = {
      'source' => site.source,
      'destination' => File.join(site.dest, lang),
      'baseurl' => ActsI18n.base(site, lang, site.config['baseurl'].to_s),
      'url' => site.config['url'],
      'lang' => lang,
      'i18n_child' => true,
      'i18n_root_baseurl' => site.config['baseurl'].to_s
    }
    options['config'] = site.config['config'] if site.config['config']
    Jekyll::Site.new(Jekyll.configuration(options)).process
  end
end
