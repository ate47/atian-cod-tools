# frozen_string_literal: true

# Loads the error lists of the repository (config/errors_*.tsv, outside of the Jekyll source) into
# site.data, so the pages can render them with {% include errors_table.html errors=site.data.errors_t89 %}.
#
# The TSV files have no header and 3 columns, the values are kept as written in the files:
#   name (string representation, can be empty) <TAB> code (decimal or hexadecimal) <TAB> description
#
# site.data.errors_<name> is an array of { 'name', 'code', 'description' }.

module ActsErrors
  COLUMNS = %w[name code description].freeze

  def self.load(path)
    File.readlines(path, chomp: true, encoding: 'UTF-8').filter_map do |line|
      line = line.chomp("\r")
      next if line.strip.empty?

      COLUMNS.zip(line.split("\t", 3)).to_h.transform_values { |v| v.to_s.strip }
    end
  end
end

Jekyll::Hooks.register :site, :post_read do |site|
  dir = File.expand_path('../config', site.source)
  site.data['errors_meta'] = {}
  Dir.glob(File.join(dir, 'errors_*.tsv')).sort.each do |path|
    key = File.basename(path, '.tsv')
    site.data[key] = ActsErrors.load(path)
    site.data['errors_meta'][key] = { 'modified' => ActsGit.modified(dir, File.basename(path)) }
    # the CI fails if the build log contains "error" or "warning", keep these words out of the messages
    Jekyll.logger.info 'Lists:', "#{key.delete_prefix('errors_')}: #{site.data[key].length} entries"
  end

  # words of the T8/T9 error coder: config/t89-errors/type<j>/words<i>.csv is the list of the word i (1-4) of the
  # type j, one word per line. site.data.error_words is { 'type1' => [words1, words2, words3, words4], 'type2' => [...] }
  words = {}
  Dir.glob(File.join(dir, 't89-errors', 'type*')).sort.each do |type_dir|
    type = File.basename(type_dir)
    words[type] = (1..4).map do |i|
      File.readlines(File.join(type_dir, "words#{i}.csv"), chomp: true, encoding: 'UTF-8')
          .map { |l| l.chomp("\r").strip }.reject(&:empty?)
    end
  end
  site.data['error_words'] = words
  Jekyll.logger.info 'Lists:', "words: #{words.map { |k, v| "#{k}=#{v.map(&:length).join('/')}" }.join(' ')}"
end
