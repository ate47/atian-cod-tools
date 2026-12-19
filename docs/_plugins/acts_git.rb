# frozen_string_literal: true

require 'open3'
require 'time'

# Git dates of the files of the site, in ISO 8601 UTC. They are empty if the file isn't committed or if the
# history isn't available (the CI checkout needs fetch-depth: 0).
module ActsGit
  def self.run(dir, *args)
    out, status = Open3.capture2('git', '-C', dir, *args, err: File::NULL)
    status.success? ? out.strip : ''
  rescue SystemCallError
    ''
  end

  def self.iso(text)
    text.to_s.empty? ? nil : Time.parse(text).utc.iso8601
  end

  # date of the last commit changing the file
  def self.modified(dir, path)
    iso(run(dir, 'log', '-1', '--format=%aI', '--', path))
  end

  # date of the first commit of the file
  def self.published(dir, path)
    iso(run(dir, 'log', '--follow', '--diff-filter=A', '--format=%aI', '--', path).lines.last)
  end
end
